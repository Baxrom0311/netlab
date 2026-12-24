/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_failrec_support.ex.c (39110 bytes, 1035 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_failrec_support.ex.c				*/
/* OPNET Model Support package			*/
/* Failure-Recovery Conf. sub-package   */

/****************************************/
/*  	Copyright (c) 1987-2008       	*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/** -- OPNET Model Support-Failure Recovery (OMS-Failrec) Architectural Overview -- **/
/**                                                                                 **/
/** CAPABILITY:                                                                     **/
/**                                                                                 **/
/** Used to fail and recover node and links in the network.							**/
/**                                                                                 **/
/** USAGE and REQUIREMENTS:                                                         **/
/**                                                                                 **/
/** OMS-Failrec uses specification from special controller nodes to "fail" and		**/
/** "recover" objects. There could be as many controller nodes in the network as	**/
/** the user desires. Data from all the nodes will be rendezvoused to globally		**/
/** fail and recover node and link objects.											**/
/**                                                                                 **/
/** IMPLEMENTATION:                                                                 **/
/**                                                                                 **/

#define OMSC_EXPORT DLLEXPORT

/***** Includes *****/

#include <opnet.h>
#include <stdlib.h>
#include <string.h>
#include <oms_tan.h>
#include <oms_failrec_support.h>

/***** Procedures  *****/

OmsT_Failrec_Info*	oms_failrec_info_record_create ();
void				oms_failrec_info_record_update (OmsT_Failrec_Info* failrec_info_ptr, 
						int failrec_object_type, Objid parent_objid, Objid failrec_attr_objid);
void				oms_failrec_schedule_action (void*, int);
void 				oms_failrec_object_status_update (OmsT_Failrec_Info * failrec_info_ptr,
						Objid target_objid, int object_type, int status);
void				oms_failrec_link_status_set (Objid link_objid, int status, OmsT_Failrec_Objtype source);
void				oms_failrec_cust_anim_update (Anvid update_anvid, Objid update_objid, 
						int update_objtype, int update_action);
Boolean				oms_failrec_time_comp_proc (const void*, const void*);
void				oms_failrec_table_print (OmsT_Failrec_Info* failrec_info_ptr);

static Objid		oms_failrec_target_object_info_obtain (Objid parent_objid, Objid failrec_attr_objid, 
						OmsT_Failrec_Objtype target_meta_objtype, int* target_objtype_ptr);
static Objid		oms_failrec_target_objid_obtain (Objid parent_objid, Objid failrec_attr_objid, 
						int target_objtype);


/***** Externally Callable Procedures  *****/
OMSC_EXPORT void
oms_failrec_info_record_init (int object_metatype, 
	Objid parent_subnet_objid, Objid failrec_attr_objid)
	{
	static OmsT_Failrec_Info*	oms_failrec_info_ptr = OPC_NIL;
	Objid						failrec_node_objid;

	/** Updates information from different controller nodes in a global		**/
	/** failure-record information data structure. A list time-ordered in	**/
	/** in this information record maintains which object (nodes or links)	**/
	/** need to failed or recovered.										**/
	FIN (oms_failrec_info_record_init (object_metatype, parent_subnet_objid, failrec_attr_objid));

	/* Check if an information record already exists to store the input		*/
	/* specifications. If not, then create a new one and initialize it.		*/
	if (oms_failrec_info_ptr == OPC_NIL)
		{
		/* Create a failure recovery management record. A list within this	*/
		/* record will contain the individual information about each action	*/
		/* (failure or recovery) to be taken place.							*/
		oms_failrec_info_ptr = oms_failrec_info_record_create ();

		/* Get the Node Failure Mode from the Failure Recovery	object.		*/
		failrec_node_objid = op_topo_parent (failrec_attr_objid);
		op_ima_obj_attr_get_int32 (failrec_node_objid, "Node Failure Mode", &oms_failrec_info_ptr->node_failure_mode);
		
		/* Obtain an animation viewer identifier, if custom animation is	*/
		/* being used. The probe should be labeled "failure_recovery" for	*/
		/* the animations to work.											*/
		oms_failrec_info_ptr->failrec_anvid = op_anim_lprobe_anvid ("failure_recovery");
		}

	/* Update entries in the failure-recovery record based on the number	*/
	/* of rows specified for "Failure/Recovery Specification" atrribute.	*/
	oms_failrec_info_record_update (oms_failrec_info_ptr, object_metatype, 
		parent_subnet_objid, failrec_attr_objid);

	FOUT;
	}


OMSC_EXPORT void
oms_failrec_info_record_init_from_file (int object_metatype, Objid parent_subnet_objid, char * filename)
	{
	static OmsT_Failrec_Info*	oms_failrec_info_ptr = OPC_NIL;
	Prg_List*					file_parse_lptr;
	int							file_parse_count, file_parse_counter; 
	char*						line_parse_str;
	Prg_List*					line_parse_lptr;
	int							line_parse_count;
	char*						tmp_name_str; 
	char*						tmp_time_str;
	char*						tmp_action_str;
	Objid						target_objid;
	double						tmp_time;
	int							tmp_action;
	int							object_type;
	OmsT_Failrec_Record*		failrec_record_ptr;
	Boolean						list_reordering_required = OPC_FALSE;
	static double				previous_event_schedule_time = OPC_DBL_INFINITY;
	char						str0[128];
	
	/** Uses oms_failrec_info_record_init () to update information in		**/
	/** failure-recovery data structures. Parsing of the file and creation	**/
	/** of a object to pass to the procedure are done here.					**/
	FIN (oms_failrec_info_record_init_from_file (object_metatype, parent_subnet_objid, filename));

	/* Check if the file exists */
	file_parse_lptr = op_prg_gdf_read (filename);

	if (file_parse_lptr == OPC_NIL)
		{			
		/** REPORT ERROR **/
		sprintf (str0, "File does not exist or could not be read. Please check the file and try again.");
		op_sim_end ("ERROR (oms_failrec_support_ex.c)", str0, OPC_NIL, OPC_NIL);
	
		FOUT;
		}

	file_parse_count = op_prg_list_size (file_parse_lptr);

	if (file_parse_count <= 0)
		{
		/** REPORT ERROR **/
		sprintf (str0, "Link failure/recovery file does not contain enough info. Please check the file and try again.");
		op_sim_end ("ERROR (oms_failrec_support_ex.c)", str0, OPC_NIL, OPC_NIL);
		
		FOUT;
		}

	/* Check if an information record already exists to store the input		*/
	/* specifications. If not, then create a new one and initialize it.		*/
	if (oms_failrec_info_ptr == OPC_NIL)
		{
		/* Create a failure recovery management record. A list within this	*/
		/* record will contain the individual information about each action	*/
		/* (failure or recovery) to be taken place.							*/
		oms_failrec_info_ptr = oms_failrec_info_record_create ();

		/* Obtain an animation viewer identifier, if custom animation is	*/
		/* being used. The probe should be labeled "failure_recovery" for	*/
		/* the animations to work.											*/
		oms_failrec_info_ptr->failrec_anvid = op_anim_lprobe_anvid ("failure_recovery");
		}

	if (object_metatype == OmsC_Failrec_Objtype_Node)
		object_type = OPC_OBJMTYPE_NODE;
	else 
		object_type = OPC_OBJMTYPE_LINK;

	for (file_parse_counter = 0; file_parse_counter < file_parse_count; file_parse_counter++)
		{
		line_parse_str = (char*) op_prg_list_access (file_parse_lptr, file_parse_counter);

		if (line_parse_str == OPC_NIL)
			{
			/** REPORT ERROR **/
			sprintf (str0, "File contains invalid line. Line %d is invalid. Please check the file and try again.", file_parse_counter+1);
			op_sim_end ("ERROR (oms_failrec_support_ex.c)", str0, OPC_NIL, OPC_NIL);
		
			FOUT;
			}

		line_parse_lptr = op_prg_str_decomp (line_parse_str, "\t");

		if (line_parse_lptr == OPC_NIL)
			{
			/** REPORT ERROR **/
			sprintf (str0, "File contains invalid line. Line %d is invalid. Please check the file and try again.", file_parse_counter+1);
			op_sim_end ("ERROR (oms_failrec_support_ex.c)", str0, OPC_NIL, OPC_NIL);
			
			FOUT;
			}
		
		line_parse_count = op_prg_list_size (line_parse_lptr);

		if (line_parse_count != OMSC_FAILREC_FILE_LINE_COUNT)
			{
			/** REPORT ERROR **/
			sprintf (str0, "File contains invalid line. Line %d is invalid. Please check the file and try again.", file_parse_counter+1);
			op_sim_end ("ERROR (oms_failrec_support_ex.c)", str0, OPC_NIL, OPC_NIL);
			
			FOUT;
			}

		tmp_name_str = (char *) op_prg_list_access (line_parse_lptr, 0);
		tmp_time_str = (char *) op_prg_list_access (line_parse_lptr, 2);
		tmp_action_str = (char *) op_prg_list_access (line_parse_lptr, 1);

		tmp_time = atof (tmp_time_str);
		/* If strcmp is zero it succeeded */
		if (strcmp (tmp_action_str, "Failure"))
			tmp_action = OPC_BOOLINT_ENABLED;
		else 
			tmp_action = OPC_BOOLINT_DISABLED;

		/* Determine target object identifier -- this object will be 	*/
		/* failed or recovered at the specified "time".					*/
		/* NOTE: If a valid object (with this name) does not exist,		*/
		/*       then we ignore this entry.								*/

		/* Determine if a hierarchical name has been specified.				*/
		if (oms_tan_name_is_hierarchical (tmp_name_str) == OPC_TRUE)
			{
			/* The target object name is hierarchical. Obtain the object	*/
			/* identifier of the targetted object.							*/
			target_objid = oms_tan_objid_from_hname_get (0, object_type, tmp_name_str);
			}
		else
			{
			/* The name is not hierarchical. This mean that the object of	*/
			/* interest must reside in the surrounding subnet. Obtain the	*/
			/* object identifier for this object.							*/
			target_objid = op_id_from_name (parent_subnet_objid, object_type, tmp_name_str);

			/* If no object is found, consider the possibility that the		*/
			/* object is in top subnet (hence its name doesn't look			*/
			/* "hierarchical") and the callee is not in the top subnet.		*/
			/* Therefore, give another try by treating the object's name	*/
			/* as a hierarchical name.										*/
			if (target_objid == OPC_OBJID_INVALID)
				target_objid = oms_tan_objid_from_hname_get (0, object_type, tmp_name_str);
			}

		if (target_objid == OPC_OBJID_INVALID)
			{
			continue;
			}
		else
			{
			/* Allocate memory to create an element in the failure-recovery		*/
			/* list. This will contain information about which module needs to	*/
			/* be acted upon, what is the scheduled time for the action, etc.	*/
			failrec_record_ptr = (OmsT_Failrec_Record *) op_prg_mem_alloc (sizeof (OmsT_Failrec_Record));

			failrec_record_ptr->target_objid = target_objid;
			failrec_record_ptr->object_type = object_metatype;
			failrec_record_ptr->time = tmp_time;
			failrec_record_ptr->action = tmp_action;

			/* Update the current count of unexecuted failure-recovery		*/
			/* entries.														*/
			oms_failrec_info_ptr->current_size++;

			/* Determine which kind of object is this entry for.			*/
			if (failrec_record_ptr->time < previous_event_schedule_time)
				{
				/* The current entry has been specified to occur earlier than	*/
				/* the the prviously scheduled one. Cancel the event scheduled	*/
				/* and schedule a new one based on the current entry.			*/
				if (op_ev_valid (oms_failrec_info_ptr->next_action_evh) == OPC_TRUE)
					{
					/* The old event should be cancelled.						*/
					op_ev_cancel (oms_failrec_info_ptr->next_action_evh);
					}
	
				/* Set the time at which the next action is sceduled.			*/
				previous_event_schedule_time = failrec_record_ptr->time;
	
				/* Schedule a new one based on the current entry's "action"		*/
				/* and specified "action time".									*/
				oms_failrec_info_ptr->next_action_evh = op_intrpt_schedule_call (
						failrec_record_ptr->time, failrec_record_ptr->action, 
						oms_failrec_schedule_action, oms_failrec_info_ptr);
				}
	
			/* Insert the newly obtained information failure-recovery record	*/
			/* manegement list.													*/
			op_prg_list_insert (oms_failrec_info_ptr->failrec_list_ptr, failrec_record_ptr, OPC_LISTPOS_TAIL);

			/* Unless it is already set, turn on the re-ordering flag to sort	*/
			/* the failure/recovery events table when we are done with parsing,	*/
			/* since we are adding new entries to an already sorted list.		*/
			if (list_reordering_required == OPC_FALSE)
				list_reordering_required = OPC_TRUE;
			}

		}

	/* Now that all the entries (i.e., number of rows) specified for the	*/
	/* current controller node have been read, check if reordering of the	*/
	/* failure-recovery table is required.									*/
	if (list_reordering_required == OPC_TRUE)
		{
		/* Sort the list in time order (so that while creating failures and	*/
		/* recoveries based on the specification, we can safely assume that	*/
		/* what is at the head of the list needs to get executed.)			*/
		op_prg_list_sort (oms_failrec_info_ptr->failrec_list_ptr, oms_failrec_time_comp_proc);
		}

	FOUT;
	}


OmsT_Failrec_Info*
oms_failrec_info_record_create ()
	{
	OmsT_Failrec_Info*		failrec_info_ptr;

	/** Creates and initializes memory used to store failure-recovery		**/
	/** specification information.											**/
	FIN (oms_failrec_info_record_create (object_type, num_failrec_entries));

	/* Allocate memory to store configuration information.					*/
	failrec_info_ptr = (OmsT_Failrec_Info *) op_prg_mem_alloc (sizeof (OmsT_Failrec_Info));

	/* Create a list to store information about individual failure or		*/
	/* recovery records (elements of type OmsT_Failrec_Record)				*/
	failrec_info_ptr->failrec_list_ptr = op_prg_list_create ();

	/* Initially the list contains zero failure recovery entries.			*/
	failrec_info_ptr->current_size = 0;

	/* Initialize the time at which teh first failure-recovery action is	*/
	/* scheduled. This will be update while parsing the given failure-		*/
	/* recovery specfication table.											*/
	failrec_info_ptr->next_action_time = OPC_DBL_INFINITY;

	/* Return the failure-receovery record information.						*/
	FRET (failrec_info_ptr);
	}


void
oms_failrec_info_record_update (OmsT_Failrec_Info* failrec_info_ptr, 
	int failrec_object_metatype, Objid parent_objid, Objid failrec_attr_objid)
	{
	int						i;
	int						num_failrec_entries;
	OmsT_Failrec_Record*	failrec_record_ptr;
	int						failrec_object_type;
	Objid					failrec_entry_objid;
	Objid					target_objid;
	Boolean					list_reordering_required = OPC_FALSE;
	static double			previous_event_schedule_time = OPC_DBL_INFINITY;

	/** Updates individual records used to control failure and recovery of	**/
	/** of object in the network.											**/
	FIN (oms_failrec_info_record_update (failrec_info_ptr, failrec_object_metatype, 
		parent_objid, failrec_attr_objid));
	
	/* Obtain the number of specifications provided for failing/recovering  */
	/* objects -- this is the count attribute of the "Failure/Recovery      */
	/* Specification" compound attribute.                                   */
	num_failrec_entries = op_topo_child_count (failrec_attr_objid, OPC_OBJTYPE_GENERIC);

	/* Loop through all the specifications and set the failure-recovery		*/
	/* individual record entry in the failure-recovery table.				*/
	for (i = 0; i < num_failrec_entries; i++)
		{
		/* Allocate memory to create an element in the failure-recovery		*/
		/* list. This will contain information about which module needs to	*/
		/* be acted upon, what is the scheduled time for the action, etc.	*/
		failrec_record_ptr = (OmsT_Failrec_Record *) op_prg_mem_alloc (sizeof (OmsT_Failrec_Record));

		/* Obtain the object identifier for each entry (i.e., row) in the	*/
		/* failure/recovery table.											*/
		failrec_entry_objid = op_topo_child (failrec_attr_objid, OPC_OBJTYPE_GENERIC, i);

		/* Determine target object identifier -- this object will be 	*/
		/* failed or recovered at the specified "time".					*/
		/* NOTE: If a valid object (with this name) does not exist,		*/
		/*       then we ignore this entry.								*/
		target_objid = oms_failrec_target_object_info_obtain (parent_objid, failrec_entry_objid,
			(OmsT_Failrec_Objtype)failrec_object_metatype, &failrec_object_type);

		/* Set the target object identifier -- this object will be "acted"	*/
		/* upon (i.e., failed or recovered) at the specified "time". If		*/
		/* a valid object (with this name) does not exist, then we ignore	*/
		/* this entry.														*/
		if (target_objid == OPC_OBJID_INVALID)
			{
			op_prg_mem_free (failrec_record_ptr);
			continue;
			}
		else
			{
			/* This is a valid object. Update the list record entry with	*/
			/* its identifier information. This will be useful while		*/
			/* setting "condition" attribute to fail or recover this object	*/
			failrec_record_ptr->target_objid = target_objid;
			failrec_record_ptr->object_type = failrec_object_type;

			/* Determine the time at which the specified object needs to be	*/
			/* failed or recovered.											*/
			op_ima_obj_attr_get (failrec_entry_objid, "Time", &(failrec_record_ptr->time));

			/* Determine what action needs to be performed on the specified		*/
			/* object at the above specified time. Possible actions are			*/
			/* "Fail" (OPC_BOOLINT_DISABLED) & "Recover" (OPC_BOOLINT_ENABLED).	*/
			op_ima_obj_attr_get (failrec_entry_objid, "Status", &(failrec_record_ptr->action));

			/* Update the current count of unexecuted failure-recovery		*/
			/* entries.														*/
			failrec_info_ptr->current_size++;

			/* Determine which kind of object is this entry for.			*/
			if (failrec_record_ptr->time < previous_event_schedule_time)
				{
				/* The current entry has been specified to occur earlier than	*/
				/* the the prviously scheduled one. Cancel the event scheduled	*/
				/* and schedule a new one based on the current entry.			*/
				if (op_ev_valid (failrec_info_ptr->next_action_evh) == OPC_TRUE)
					{
					/* The old event should be cancelled.						*/
					op_ev_cancel (failrec_info_ptr->next_action_evh);
					}
	
				/* Set the time at which the next action is sceduled.			*/
				previous_event_schedule_time = failrec_record_ptr->time;
	
				/* Schedule a new one based on the current entry's "action"		*/
				/* and specified "action time".									*/
				failrec_info_ptr->next_action_evh = op_intrpt_schedule_call (
						failrec_record_ptr->time, failrec_record_ptr->action, 
						oms_failrec_schedule_action, failrec_info_ptr);
				}
	
			/* Insert the newly obtained information failure-recovery record	*/
			/* manegement list.													*/
			op_prg_list_insert (failrec_info_ptr->failrec_list_ptr, failrec_record_ptr, OPC_LISTPOS_TAIL);

			/* Unless it is already set, turn on the re-ordering flag to sort	*/
			/* the failure/recovery events table when we are done with parsing,	*/
			/* since we are adding new entries to an already sorted list.		*/
			if (list_reordering_required == OPC_FALSE)
				list_reordering_required = OPC_TRUE;
			}
		}
				
	/* Now that all the entries (i.e., number of rows) specified for the	*/
	/* current controller node have been read, check if reordering of the	*/
	/* failure-recovery table is required.									*/
	if (list_reordering_required == OPC_TRUE)
		{
		/* Sort the list in time order (so that while creating failures and	*/
		/* recoveries based on the specification, we can safely assume that	*/
		/* what is at the head of the list needs to get executed.)			*/
		op_prg_list_sort (failrec_info_ptr->failrec_list_ptr, oms_failrec_time_comp_proc);
		}

	FOUT;
	}

void
oms_failrec_schedule_action (void* failrec_ptr, int action)
	{
	OmsT_Failrec_Record*		failrec_record_ptr;
	OmsT_Failrec_Record*		next_failrec_record_ptr;
	OmsT_Failrec_Info* 		   	failrec_info_ptr;

	/** This procedure is called by the Simulation Kernel when a procedure	**/
	/** call interrupt occurs, which is the signal that a new object should	**/
	/** new be failed or recovered based on the code (i.e., action) with	**/
	/** which this interrupt was scheduled.									**/
	FIN (oms_failrec_schedule_action (failrec_info_ptr, int action));
	
	failrec_info_ptr = (OmsT_Failrec_Info*) failrec_ptr;

    /* If the simulation is run in debug mode and a printing of the failure */
	/* recovery specification is desired, print it.                         */
	if (op_prg_odb_ltrace_active ("print_failrec_table") == OPC_TRUE)
		{
		/* Print the failure-recovery table build after reading input specs */
		oms_failrec_table_print (failrec_info_ptr);
		}

	/* The failure-recovery information record maintains a time-ordered		*/
	/* list of actions that need to be performed on the objects in the		*/
	/* network.																*/
	failrec_record_ptr = (OmsT_Failrec_Record *) 
			op_prg_list_remove (failrec_info_ptr->failrec_list_ptr, OPC_LISTPOS_HEAD);

	/* Update the status of the target object.								*/
	oms_failrec_object_status_update (failrec_info_ptr, failrec_record_ptr->target_objid, 
		failrec_record_ptr->object_type, action);
	
	/* Update custom animation with the new information only if enabled.	*/
	if (failrec_info_ptr->failrec_anvid != OPC_ANIM_ANVID_NONE)
		{
		oms_failrec_cust_anim_update (failrec_info_ptr->failrec_anvid, failrec_record_ptr->target_objid, 
			failrec_record_ptr->object_type, action);
		}

	/* Decrement the current size maintained in the failure-recovery		*/
	/* information specification.											*/
	failrec_info_ptr->current_size--;

	/* Schedule the next action from the failure-recover activity table.	*/
	if (failrec_info_ptr->current_size > 0)
		{
		/* Determine the time for next action item.							*/
		next_failrec_record_ptr = (OmsT_Failrec_Record *) 
			op_prg_list_access (failrec_info_ptr->failrec_list_ptr, OPC_LISTPOS_HEAD);

		/* More action items remain. Schedule the next one.					*/
		failrec_info_ptr->next_action_evh = op_intrpt_schedule_call (
			next_failrec_record_ptr->time, next_failrec_record_ptr->action, 
			oms_failrec_schedule_action, failrec_info_ptr);
		}

	/* Free the memory used by the completed action item.					*/
	op_prg_mem_free (failrec_record_ptr);
	
	FOUT;
	}

void 
oms_failrec_object_status_update (OmsT_Failrec_Info *failrec_info_ptr, Objid target_objid, int object_type, int status)
	{
	int						num_links, link_index;
	Objid					link_objid;
	

	/** Update the status of the target object. When a node goes down, it 	**/
	/** may also fail all of its connected links, thus modeling a loss of	**/
	/** carrier on the links. This behavior can be controlled by the Node 	**/
	/** Failure	Mode attribute.												**/
	FIN (oms_failrec_object_status_update (failrec_info_ptr, target_objid, object_type, status));

	/* If the Node Failure Mode is set to "Node Only" then simply set		*/
	/* the condition attribute for the object of interest.					*/
	if (failrec_info_ptr->node_failure_mode == OmsC_Failrec_Failure_Mode_Node_Only) 
		{
		op_ima_obj_attr_set (target_objid, "condition", status);
		}
	
	/* If the Node Failure Mode is set to "Node and attached links".		*/
	else
		{
		switch (object_type)
			{
			/* If target object is a fixed node. 				*/
			case OPC_OBJTYPE_NDFIX: 

				/* Don't fail the node itself if we are			*/
				/* modeling the node's failure by only failing	*/
				/* the links around it.							*/
				if (failrec_info_ptr->node_failure_mode != OmsC_Failrec_Failure_Mode_Attached_Links_Only) 
					{
					/* Set the status for the node.				*/
					op_ima_obj_attr_set (target_objid, "condition", status);
					}

				/* Modify all the links connected to this node.	*/
				num_links = op_topo_assoc_count (target_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
				for (link_index = 0; link_index < num_links; link_index++)
					{
					/* Get the current connected link object.	*/
					link_objid = op_topo_assoc (target_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, link_index);
			
					/* Set the status for this link.			*/
					oms_failrec_link_status_set (link_objid, status, OmsC_Failrec_Objtype_Node);
					}
				break;
		
			/* If the target object is a duplex or simplex link.*/
			case OPC_OBJTYPE_LKDUP: 
			case OPC_OBJTYPE_LKSIMP:
				/* Set the status for this link.				*/
				oms_failrec_link_status_set (target_objid, status, OmsC_Failrec_Objtype_Link);
				break;

			/* For all other cases ...							*/	
			default:  
				/* Just set the condition attribute.			*/
				op_ima_obj_attr_set (target_objid, "condition", status);
				break;
			}	
		}

	FOUT;
	}

void
oms_failrec_link_status_set (Objid link_objid, int status, OmsT_Failrec_Objtype source)
	{
	static List *			failed_links_list_ptr = OPC_NIL;
	static Pmohandle		failed_links_pmh;
	int						num_links, link_index;
	OmsT_Link_Fail_Info 	*cur_link_info_ptr, *failed_link_info_ptr;
	

	/** Set the status of a link, based on whether it was failed/recoverd	**/
	/** by itself or by virtue of being connected to a node.				**/
	FIN (oms_failrec_link_status_set (link_objid, status, source));

	/* If this is the first call to this procedure	*/
	/* initialize the list of failed links. Also	*/
	/* create a pooled memory handle.				*/
	if (failed_links_list_ptr == OPC_NIL)
		{
		failed_links_list_ptr = op_prg_list_create ();
		failed_links_pmh = op_prg_pmo_define ("OMS Failed Links", sizeof (OmsT_Link_Fail_Info), 5); 
		}
	
	/* Loop through the list of failed links.		*/
	num_links = op_prg_list_size (failed_links_list_ptr);
	for (link_index = 0, failed_link_info_ptr = OPC_NIL; link_index < num_links; link_index++)
		{
		/* Retrieve the link_index'th link_info_ptr */
		cur_link_info_ptr = (OmsT_Link_Fail_Info *) op_prg_list_access (failed_links_list_ptr, link_index);
		
		/* If we found this link in the list ...	*/
		if (cur_link_info_ptr->link_objid == link_objid)
			{
			failed_link_info_ptr = cur_link_info_ptr;
			break;
			}
		}
	
	/* If we could not find the link in the list, 	*/
	/* create a link_info_ptr for this link.		*/
	if (failed_link_info_ptr == OPC_NIL)
		{
		failed_link_info_ptr = (OmsT_Link_Fail_Info *) op_prg_pmo_alloc (failed_links_pmh);
		failed_link_info_ptr->link_objid = link_objid;
		failed_link_info_ptr->link_failed = 0;
		failed_link_info_ptr->node_failed = 0;

		/* Set the link_index to point to this rec.	*/
		link_index = op_prg_list_size (failed_links_list_ptr);

		/* Insert this link into the list.			*/
		op_prg_list_insert (failed_links_list_ptr, failed_link_info_ptr, OPC_LISTPOS_TAIL);
		}

	/* If the link is to be failed ...				*/
	if (status == OPC_BOOLINT_DISABLED)
		{
		/* Set the condition attribute of the link.	*/
		op_ima_obj_attr_set (link_objid, "condition", status);
		
		/* Specify how the link was failed.			*/
		if (source == OmsC_Failrec_Objtype_Node)
			{
			/* In case of node failure, the node at	*/
			/* either end of the link could fail,so	*/
			/* keep count of node failures.			*/
			failed_link_info_ptr->node_failed++;
			}
		else
			{
			/* For link failure, just say it failed.*/
			failed_link_info_ptr->link_failed++;
			}
		}	
	
	/* If the link is to be recovered				*/
	else
		{
		/* Specify how the link was recovered.		*/
		if (source == OmsC_Failrec_Objtype_Node)
			{
			/* In case of node recovery, decrement	*/
			/* the count of node failures.			*/
			failed_link_info_ptr->node_failed--;
			}
		else
			{
			/* For link recovery, say it recovered.	*/
			failed_link_info_ptr->link_failed--;
			}
		
		/* A link can only be recovered if the link	*/
		/* itself and all connecting nodes are up.	*/
		if ((failed_link_info_ptr->link_failed == 0) &&
			(failed_link_info_ptr->node_failed == 0))
			{
			/* Recover the link.					*/
			op_ima_obj_attr_set (link_objid, "condition", OPC_BOOLINT_ENABLED);
		
			/* Remove this link from the list.		*/
			op_prg_list_remove (failed_links_list_ptr, link_index);

			/* Free memory used by the link_info_ptr*/
			op_prg_mem_free (failed_link_info_ptr);
			}
		}
	
	FOUT;
	
	}

void
oms_failrec_cust_anim_update (Anvid update_anvid, Objid update_objid, int update_objtype, int update_action)
	{
	char			update_objname [512];

	/** Updates the animation features when object status changes. E.g.,	**/
	/** link colors toggle between red and black when link status changes.	**/
	FIN (oms_failrec_cust_anim_update (update_anvid, update_objid, update_objtype, update_action));
	
	/* Obtain the name of the object to be updated.							*/
	op_ima_obj_attr_get (update_objid, "name", update_objname);

	/* Perform action based on the object type (link or node to be updated.	*/
	switch (update_objtype)
		{
		case OPC_OBJTYPE_LKDUP:
			{
			/* This is a duplex link. Change the color of the link based on	*/
			/* current condition to be set.									*/
			if (update_action == OPC_BOOLINT_ENABLED)
				{
				/* Link is becoming active -- change its color to black.	*/
				op_anim_ime_nobj_update (update_anvid, OPC_ANIM_OBJTYPE_DUPLINK, update_objname,
					OPC_ANIM_OBJ_ATTR_COLOR, OPC_ANIM_COLOR_BLACK, OPC_EOL);
				}
			else
				{
				/* Link is becoming dead -- change its color to red.		*/
				op_anim_ime_nobj_update (update_anvid, OPC_ANIM_OBJTYPE_DUPLINK, update_objname,
					OPC_ANIM_OBJ_ATTR_COLOR, OPC_ANIM_COLOR_RED, OPC_EOL);
				}

			break;
			}

		case OPC_OBJTYPE_LKSIMP:
			{
			/* This is a simplex link. Change the color of the link based 	*/
			/* on current condition to be set.								*/
			if (update_action == OPC_BOOLINT_ENABLED)
				{
				/* Link is becoming active -- change its color to black.	*/
				op_anim_ime_nobj_update (update_anvid, OPC_ANIM_OBJTYPE_SIMPLINK, update_objname,
					OPC_ANIM_OBJ_ATTR_COLOR, OPC_ANIM_COLOR_BLACK, OPC_EOL);
				}
			else
				{
				/* Link is becoming dead -- change its color to red.		*/
				op_anim_ime_nobj_update (update_anvid, OPC_ANIM_OBJTYPE_SIMPLINK, update_objname,
					OPC_ANIM_OBJ_ATTR_COLOR, OPC_ANIM_COLOR_RED, OPC_EOL);
				}

			break;
			}

		default:
			{
			/* Other object are not implemented yet.						*/
			break;
			}
		}

	FOUT;
	}


int
oms_failrec_time_comp_proc (const void* failrec_ptr1, const void* failrec_ptr2)
	{
    /** Performs comparison between the two input arguments to provide		**/
	/** information necessary for sorting the lists maintained for keeping	**/
	/** failure-recovery action items in a time-ordered manner. Compares	**/
	/** the following three conditions to determine the location of the		**/
	/** elements w.r.t. each other: 1) element should be placed closer to	**/
	/** the headof the list, 2) closer to the tail, or 3) no-op if the two	**/
	/** elements are equal.													**/
	OmsT_Failrec_Record* 		failrec_a_ptr;
	OmsT_Failrec_Record* 		failrec_b_ptr;
	
	FIN (oms_failrec_time_comp_proc (failrec_a_ptr, failrec_b_ptr));
	
	failrec_a_ptr = (OmsT_Failrec_Record*) failrec_ptr1;
	failrec_b_ptr = (OmsT_Failrec_Record*) failrec_ptr2;
	
		
	if (failrec_a_ptr->time < failrec_b_ptr->time)
		{
		/* Pointer a should be included closer to the head of the list. */
		FRET (1);
		}

	else if (failrec_a_ptr->time > failrec_b_ptr->time)
		{
		/* Pointer b should be included closer to the head of the list. */
		FRET (-1);
		}

	else 
		{
		FRET (0);
		}
	}


void
oms_failrec_table_print (OmsT_Failrec_Info* failrec_info_ptr)
	{
	int							i;
	OmsT_Failrec_Record*        failrec_record_ptr;
	char						action [10];
	char						object_name [OMSC_HNAME_MAX_LEN];
	Boolean						first_link_failrec_entry_processed = OPC_FALSE;
	int							first_node_entry_index = -1;

	/** Prints the contents of the pending failure recovery records.	**/
	FIN (oms_failrec_table_print (failrec_info_ptr));

	/* Loop through all the entries in the failure recovery record and	*/
	/* print details based on whether it's a node or a link.			*/
	for (i = 0; i < failrec_info_ptr->current_size; i++)
		{
		/* Obtain the i_th entry from the record list maintained by the	*/
		/* the failure recovery information element.					*/
		failrec_record_ptr = (OmsT_Failrec_Record *) 
				op_prg_list_access (failrec_info_ptr->failrec_list_ptr, i);

		/* Check whether the table entry is for a link object.			*/
		if ((failrec_record_ptr->object_type == OPC_OBJTYPE_LKDUP) || 
			(failrec_record_ptr->object_type == OPC_OBJTYPE_LKSIMP))
			{
			/* Check this is the first entry for a link failure.		*/
			if (first_link_failrec_entry_processed == OPC_FALSE)
				{
				first_link_failrec_entry_processed = OPC_TRUE;

				/* Print header for displaying link objects actions.	*/
				printf ("\n\tLink Failure/Recovery Table at time = %.4f:\n", op_sim_time ());
				printf ("\t*************************************************\n");
				printf ("\t   Time         Action       Link Name\n");
				printf ("\t   ----         ------       ---------\n");
				}

			/* What is the action specified for this entry.				*/
			if (failrec_record_ptr->action == OPC_BOOLINT_DISABLED)
			  	{
			  	sprintf (action, "Fail");
				}
			else
			  	{
			    sprintf (action, "Recover");
			  	}
			
			/* What is the name of the object that this entry works on?	*/
			oms_tan_hname_get (failrec_record_ptr->target_objid, object_name);

			/* Print the link failure or recovery details.				*/
			printf ("\t   %-9.2f    %-8s     %s\n", failrec_record_ptr->time, action, object_name);
			}

		/* Else the object is a node object. We will print the node		*/
		/* object failure recovery records later when we are done with	*/
		/* the link records. Record the index of the record for quicker	*/
		/* access while printing.										*/
		else if (first_node_entry_index < 0)
		  	first_node_entry_index = i;
		}

	/* Check whether we have also some node object failure recovery		*/
	/* records.															*/
	if (first_node_entry_index >= 0)
	  	{
	    /* Print header for displaying node objects actions.			*/
	    printf ("\n\tNode Failure/Recovery Table at time = %.4f:\n", op_sim_time ());
		printf ("\t*************************************************\n");
		printf ("\t   Time         Action       Node Name\n");
		printf ("\t   ----         ------       ---------\n");

		/* Go over the list of records starting from the first node		*/
		/* object record.												*/
		for (i = first_node_entry_index; i < failrec_info_ptr->current_size; i++)
			{
			/* Obtain the i_th entry from the record list maintained by */
			/* the failure recovery information element.				*/
			failrec_record_ptr = (OmsT_Failrec_Record *) 
				op_prg_list_access (failrec_info_ptr->failrec_list_ptr, i);

			/* Make sure it is not one of the link object records,		*/
			/* which are also in the same list.							*/
			if ((failrec_record_ptr->object_type != OPC_OBJTYPE_LKDUP) && 
				(failrec_record_ptr->object_type != OPC_OBJTYPE_LKSIMP))
				{
				/* What is the action specified for this entry.			*/
				if (failrec_record_ptr->action == OPC_BOOLINT_DISABLED)
			  		{
			  		sprintf (action, "Fail");
					}
				else
			  		{
			    	sprintf (action, "Recover");
			  		}
			
				/* What is the name of the object that this entry works	*/
				/* on?													*/
				oms_tan_hname_get (failrec_record_ptr->target_objid, object_name);

				/* Print the link failure or recovery details.			*/
				printf ("\t   %-9.2f    %-8s     %s\n", failrec_record_ptr->time, action, object_name);
				}
			}
		}

	FOUT;
	}


/**** Internally Callable Procedures *****/

static Objid
oms_failrec_target_object_info_obtain (Objid parent_objid, Objid failrec_entry_objid, 
	OmsT_Failrec_Objtype failrec_object_type, int* target_objtype_ptr)
	{
	Objid			target_objid = OPC_OBJID_INVALID;

	/** This function determine the object identifer to be		**/
	/** failed/recovered. This is based on the assumption that	**/
	/**	the name of the object is unique across the surrounding	**/
	/** subnet (e.g, a simplex and a duplex link cannot have	**/
	/** the same name in a subnet. Note that the tool enforces	**/
	/** this condition anyways.)								**/
	FIN (oms_failrec_target_object_info_obtain (parent_objid, failrec_entry_objid, 
		failrec_object_type, target_objtype_ptr));

	/* Process based on the specified generic object type.	*/
	switch (failrec_object_type)
		{
		case OmsC_Failrec_Objtype_Node:
			{
			/* We are dealing with a node object. It can be any	*/
			/* of three node types, e.g., mobile, satellite or	*/
			/* fixed nodes. Hence, use a metatype symbol while	*/
			/* searching for node's object id.					*/
			if ((target_objid = oms_failrec_target_objid_obtain (parent_objid, 
				failrec_entry_objid, OPC_OBJMTYPE_NODE)) != OPC_OBJID_INVALID)
				{
				/* Store the type of the node object.			*/
				*target_objtype_ptr = op_id_to_type (target_objid);
				}
			else
				{
				/* The node is not found.						*/
				*target_objtype_ptr = (int) OPC_OBJTYPE_INVALID;
				}

			break;
			}

		case OmsC_Failrec_Objtype_Link:
			{
			/* This must be a link. Obtain its object ID.	*/
			if ((target_objid = oms_failrec_target_objid_obtain (parent_objid, 
				failrec_entry_objid, OPC_OBJMTYPE_LINK)) != OPC_OBJID_INVALID)
				{
				/* Store the type of the link.	*/
				*target_objtype_ptr = op_id_to_type (target_objid);
				}
			else
				{
				/* Link is not found.	*/
				*target_objtype_ptr = (int) OPC_OBJTYPE_INVALID;
				}

			break;
			}

		default:
			{
			/* Unknown/unsupported object type.	*/
			*target_objtype_ptr = (int) OPC_OBJTYPE_INVALID;
			target_objid = OPC_OBJID_INVALID;

			break;
			}
		}

	/* Return the target object identifier.	*/
	FRET (target_objid);
	}


static Objid
oms_failrec_target_objid_obtain (Objid parent_objid, Objid failrec_entry_objid, int object_type)
	{
	char		object_name_value [512];
	Objid		target_objid = OPC_OBJID_INVALID;

	/** Uses the topology analysis OMS package to determine the target	**/
	/** object identifer.												**/
	FIN (oms_failrec_target_objid_obtain (parent_objid, failrec_entry_objid, object_type));

	/* Obtain the name of the object to be acted upon. It could be		*/
	/* specified either as a hierarchical name or just as a valid		*/
	/* object name in the subnet surrounding the "callee" node. The		*/
	/* plain name takes precedence over the hierarchical name.			*/
	op_ima_obj_attr_get (failrec_entry_objid, "Name", object_name_value);

	/* Determine if a hierarchical name has been specified.				*/
	if (oms_tan_name_is_hierarchical (object_name_value) == OPC_TRUE)
		{
		/* The target object name is hierarchical. Obtain the object	*/
		/* identifier of the targetted object.							*/
		target_objid = oms_tan_objid_from_hname_get (0, object_type, object_name_value);
		}
	else
		{
		/* The name is not hierarchical. This mean that the object of	*/
		/* interest must reside in the surrounding subnet. Obtain the	*/
		/* object identifier for this object.							*/
		target_objid = op_id_from_name (parent_objid, object_type, object_name_value);
		
		/* If no object is found, consider the possibility that the		*/
		/* object is in top subnet (hence its name doesn't look			*/
		/* "hierarchical") and the callee is not in the top subnet.		*/
		/* Therefore, give another try by treating the object's name	*/
		/* as a hierarchical name.										*/
		if (target_objid == OPC_OBJID_INVALID)
			target_objid = oms_tan_objid_from_hname_get (0, object_type, object_name_value);
		}
			
	FRET (target_objid);
	}
	
