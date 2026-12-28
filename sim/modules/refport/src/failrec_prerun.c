/* failrec_prerun.c -- the reference's Failure Recovery schedules, read and carried out before the
 * run (src/failrec_prerun.h says why).
 *
 * PROVENANCE: ours, with two fenced exceptions. Between the REFERENCE-COPY BEGIN and END lines
 * below stand (1) the reference's oms_failrec_target_object_info_obtain and
 * oms_failrec_target_objid_obtain, verbatim -- they are static in ref/src/oms_failrec_support.ex.c
 * and cannot be called from here -- and (2) its oms_failrec_info_record_update,
 * oms_failrec_object_status_update and oms_failrec_link_status_set, ADAPTED where marked. The
 * original is ~/opnet_std/std/utilities/oms/oms_failrec_support.ex.c (OPNET Modeler 14.5 standard
 * model library), used under the permission recorded in sim/CONTRACT.md.
 *
 * Why copies and not calls: the reference's procedures schedule a call for each row and write the
 * object's `condition` when it comes. Before the run there is no kernel to schedule in, and during
 * it a node's or link's `condition` may change only as its timeline already says
 * (src/opnet_c_shim.cpp, condition_write_agrees). The copies keep the reference's parse, its order
 * and its link bookkeeping, and record each write instead of making it. Everything they call --
 * the attribute and topology KPs, op_id_from_name, oms_tan's name lookup, the reference's own
 * oms_failrec_info_record_create, the list sort and the reference's own comparator -- is the code
 * the run will call, so the writes recorded here are the ones the reference's process will make;
 * and the run checks each one as the process makes it. */

#include <opnet.h>
#include <string.h>

#include "oms_failrec_support.h"
/* oms_tan.h declares two procedures without a prototype (:82, :85); Clang's -Wpedantic reports
 * that and GCC's does not, as for src/ip_rte_bridge.c's reference headers. */
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wstrict-prototypes"
#endif
#include "oms_tan.h"
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif

#include "failrec_prerun.h"

/* Defined in ref/src/oms_failrec_support.ex.c (:320 and :776), extern there and declared in no
 * header. */
OmsT_Failrec_Info*	oms_failrec_info_record_create (void);
int					oms_failrec_time_comp_proc (const void* failrec_ptr1, const void* failrec_ptr2);

struct NetlabFailrecSchedule
	{
	OmsT_Failrec_Info*		info_ptr;						/* oms_failrec_info_record_init's static record	*/
	double					previous_event_schedule_time;	/* oms_failrec_info_record_update's static		*/
	int						pending_action;					/* the code the pending call carries			*/
	List*					failed_links_list_ptr;			/* oms_failrec_link_status_set's static		*/
	double					now;							/* the time of the call being carried out		*/
	NetlabFailrecWriteSink	sink;
	void*					ctx;
	};

/* Where the copies below write `condition`: to the caller, at the time of the call. */
static void
netlab_failrec_condition_write (NetlabFailrecSchedule* sched, Objid objid, int value)
	{
	if (sched->sink != OPC_NIL)
		sched->sink (sched->ctx, sched->now, (long long) objid, value);
	}

/* The copied procedures' own forward declarations (ref/src/oms_failrec_support.ex.c:58-61). */
static Objid		oms_failrec_target_object_info_obtain (Objid parent_objid, Objid failrec_attr_objid,
						OmsT_Failrec_Objtype failrec_object_type, int* target_objtype_ptr);
static Objid		oms_failrec_target_objid_obtain (Objid parent_objid, Objid failrec_attr_objid,
						int object_type);
static void			netlab_failrec_link_status_set (NetlabFailrecSchedule* sched, Objid link_objid, int status,
						OmsT_Failrec_Objtype source);

/* ---- REFERENCE-COPY BEGIN: oms_failrec_support.ex.c, the installation's lines 922-1034 (the tree's
 * ref/src copy, 926-1038), verbatim. ---- */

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

/* ---- REFERENCE-COPY END ---- */

/* ---- REFERENCE-COPY BEGIN: oms_failrec_support.ex.c, the installation's lines 344-463, 528-593 and
 * 595-703 (the tree's ref/src copy, 348-467, 532-597 and 599-707), ADAPTED where marked: renamed,
 * the static state is the schedule's, no event is scheduled or cancelled, and each `condition`
 * write goes to netlab_failrec_condition_write. ---- */

static void
netlab_failrec_info_record_update (NetlabFailrecSchedule* sched, OmsT_Failrec_Info* failrec_info_ptr,
	int failrec_object_metatype, Objid parent_objid, Objid failrec_attr_objid)
	{
	int						i;
	int						num_failrec_entries;
	OmsT_Failrec_Record*	failrec_record_ptr;
	int						failrec_object_type;
	Objid					failrec_entry_objid;
	Objid					target_objid;
	Boolean					list_reordering_required = OPC_FALSE;
	/* ADAPTED: the reference's function-static previous_event_schedule_time is the schedule's.	*/

	/** Updates individual records used to control failure and recovery of	**/
	/** of object in the network.											**/
	FIN (netlab_failrec_info_record_update (failrec_info_ptr, failrec_object_metatype, 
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
			if (failrec_record_ptr->time < sched->previous_event_schedule_time)
				{
				/* The current entry has been specified to occur earlier than	*/
				/* the the prviously scheduled one. Cancel the event scheduled	*/
				/* and schedule a new one based on the current entry.			*/
				/* ADAPTED: no event is cancelled or scheduled before the run. What	*/
				/* the pending call would carry is kept: its code is this row's		*/
				/* action, and oms_failrec_schedule_action applies that code to		*/
				/* whichever record heads the sorted list when it fires.				*/
	
				/* Set the time at which the next action is sceduled.			*/
				sched->previous_event_schedule_time = failrec_record_ptr->time;
	
				sched->pending_action = failrec_record_ptr->action;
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

static void
netlab_failrec_object_status_update (NetlabFailrecSchedule* sched, OmsT_Failrec_Info *failrec_info_ptr, Objid target_objid, int object_type, int status)
	{
	int						num_links, link_index;
	Objid					link_objid;
	

	/** Update the status of the target object. When a node goes down, it 	**/
	/** may also fail all of its connected links, thus modeling a loss of	**/
	/** carrier on the links. This behavior can be controlled by the Node 	**/
	/** Failure	Mode attribute.												**/
	FIN (netlab_failrec_object_status_update (failrec_info_ptr, target_objid, object_type, status));

	/* If the Node Failure Mode is set to "Node Only" then simply set		*/
	/* the condition attribute for the object of interest.					*/
	if (failrec_info_ptr->node_failure_mode == OmsC_Failrec_Failure_Mode_Node_Only) 
		{
		netlab_failrec_condition_write (sched, target_objid, status);	/* ADAPTED */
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
					netlab_failrec_condition_write (sched, target_objid, status);	/* ADAPTED */
					}

				/* Modify all the links connected to this node.	*/
				num_links = op_topo_assoc_count (target_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
				for (link_index = 0; link_index < num_links; link_index++)
					{
					/* Get the current connected link object.	*/
					link_objid = op_topo_assoc (target_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, link_index);
			
					/* Set the status for this link.			*/
					netlab_failrec_link_status_set (sched, link_objid, status, OmsC_Failrec_Objtype_Node);	/* ADAPTED */
					}
				break;
		
			/* If the target object is a duplex or simplex link.*/
			case OPC_OBJTYPE_LKDUP: 
			case OPC_OBJTYPE_LKSIMP:
				/* Set the status for this link.				*/
				netlab_failrec_link_status_set (sched, target_objid, status, OmsC_Failrec_Objtype_Link);	/* ADAPTED */
				break;

			/* For all other cases ...							*/	
			default:  
				/* Just set the condition attribute.			*/
				netlab_failrec_condition_write (sched, target_objid, status);	/* ADAPTED */
				break;
			}	
		}

	FOUT;
	}

static void
netlab_failrec_link_status_set (NetlabFailrecSchedule* sched, Objid link_objid, int status, OmsT_Failrec_Objtype source)
	{
	/* ADAPTED: the reference's static list is the schedule's, and its pooled memory plain.	*/
	List *					failed_links_list_ptr = sched->failed_links_list_ptr;
	int						num_links, link_index;
	OmsT_Link_Fail_Info 	*cur_link_info_ptr, *failed_link_info_ptr;
	

	/** Set the status of a link, based on whether it was failed/recoverd	**/
	/** by itself or by virtue of being connected to a node.				**/
	FIN (netlab_failrec_link_status_set (link_objid, status, source));

	/* If this is the first call to this procedure	*/
	/* initialize the list of failed links. Also	*/
	/* create a pooled memory handle.				*/
	if (failed_links_list_ptr == OPC_NIL)
		{
		failed_links_list_ptr = sched->failed_links_list_ptr = op_prg_list_create ();	/* ADAPTED */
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
		failed_link_info_ptr = (OmsT_Link_Fail_Info *) op_prg_mem_alloc (sizeof (OmsT_Link_Fail_Info));	/* ADAPTED */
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
		netlab_failrec_condition_write (sched, link_objid, status);	/* ADAPTED */
		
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
			netlab_failrec_condition_write (sched, link_objid, OPC_BOOLINT_ENABLED);	/* ADAPTED */
		
			/* Remove this link from the list.		*/
			op_prg_list_remove (failed_links_list_ptr, link_index);

			/* Free memory used by the link_info_ptr*/
			op_prg_mem_free (failed_link_info_ptr);
			}
		}
	
	FOUT;
	
	}

/* ---- REFERENCE-COPY END ---- */

NetlabFailrecSchedule*
netlab_failrec_schedule_create (void)
	{
	NetlabFailrecSchedule*	sched;

	sched = (NetlabFailrecSchedule*) op_prg_mem_alloc (sizeof (NetlabFailrecSchedule));
	memset (sched, 0, sizeof (NetlabFailrecSchedule));
	sched->previous_event_schedule_time = OPC_DBL_INFINITY;
	return sched;
	}

/* oms_failrec_info_record_init (ref/src/oms_failrec_support.ex.c:65-102), with the static record
 * the schedule's and no animation probe (this product's kernel answers none,
 * OPC_ANIM_ANVID_NONE, and the probe only drives the custom animation). */
static void
netlab_failrec_info_record_init (NetlabFailrecSchedule* sched, int object_metatype, Objid parent_subnet_objid,
	Objid failrec_attr_objid)
	{
	Objid		failrec_node_objid;

	if (sched->info_ptr == OPC_NIL)
		{
		sched->info_ptr = oms_failrec_info_record_create ();
		failrec_node_objid = op_topo_parent (failrec_attr_objid);
		op_ima_obj_attr_get_int32 (failrec_node_objid, "Node Failure Mode", &sched->info_ptr->node_failure_mode);
		}
	netlab_failrec_info_record_update (sched, sched->info_ptr, object_metatype, parent_subnet_objid, failrec_attr_objid);
	}

int
netlab_failrec_schedule_read (NetlabFailrecSchedule* sched, long long module_objid, int* file_used)
	{
	/* ref/src/oms_failrec.pr.c:128-167, the `init` enter executives, with op_id_self () the module.	*/
	/* The reference's temporaries are not initialised (:111-116), so a compound or a file name its	*/
	/* read does not answer would be whatever the stack held; here they start invalid and NOT_USED.	*/
	Objid		my_objid = (Objid) module_objid;
	Boolean		failrec_modeling = OPC_FALSE;
	Objid		node_objid;
	Objid		subnet_objid;
	Objid		node_failrec_comp_attr_objid = OPC_OBJID_INVALID;
	Objid		link_failrec_comp_attr_objid = OPC_OBJID_INVALID;
	char		link_failrec_file_str[128];

	*file_used = 0;
	op_ima_obj_attr_get (my_objid, "Failure/Recovery Modeling", &failrec_modeling);
	if (failrec_modeling != OPC_TRUE)
		return 0;
	node_objid = op_topo_parent (my_objid);
	subnet_objid = op_topo_parent (node_objid);
	op_ima_obj_attr_get (my_objid, "Node Failure/Recovery Configuration", &node_failrec_comp_attr_objid);
	op_ima_obj_attr_get (my_objid, "Link Failure/Recovery Configuration", &link_failrec_comp_attr_objid);
	netlab_failrec_info_record_init (sched, OmsC_Failrec_Objtype_Node, subnet_objid, node_failrec_comp_attr_objid);
	netlab_failrec_info_record_init (sched, OmsC_Failrec_Objtype_Link, subnet_objid, link_failrec_comp_attr_objid);
	strcpy (link_failrec_file_str, "NOT_USED");
	op_ima_obj_attr_get (my_objid, "Link Failure/Recovery Configuration File", link_failrec_file_str);
	if (strcmp (link_failrec_file_str, "NOT_USED"))
		*file_used = 1;
	return 1;
	}

void
netlab_failrec_schedule_execute (NetlabFailrecSchedule* sched, NetlabFailrecWriteSink sink, void* ctx)
	{
	OmsT_Failrec_Info*		failrec_info_ptr = sched->info_ptr;
	OmsT_Failrec_Record*	failrec_record_ptr;
	OmsT_Failrec_Record*	next_failrec_record_ptr;
	int						action;

	/* oms_failrec_schedule_action (ref/src/oms_failrec_support.ex.c:469-529), call after call. The	*/
	/* first call is at the time and with the code of the row that scheduled it last				*/
	/* (oms_failrec_info_record_update); it acts on whichever record heads the sorted list (:495-496).	*/
	/* Each later call is scheduled for the new head, at its time with its code (:516-523).		*/
	if (failrec_info_ptr == OPC_NIL)
		return;
	sched->sink = sink;
	sched->ctx = ctx;
	sched->now = sched->previous_event_schedule_time;
	action = sched->pending_action;
	while (failrec_info_ptr->current_size > 0)
		{
		failrec_record_ptr = (OmsT_Failrec_Record *) 
			op_prg_list_remove (failrec_info_ptr->failrec_list_ptr, OPC_LISTPOS_HEAD);
		netlab_failrec_object_status_update (sched, failrec_info_ptr, failrec_record_ptr->target_objid, 
			failrec_record_ptr->object_type, action);
		failrec_info_ptr->current_size--;
		if (failrec_info_ptr->current_size > 0)
			{
			next_failrec_record_ptr = (OmsT_Failrec_Record *) 
				op_prg_list_access (failrec_info_ptr->failrec_list_ptr, OPC_LISTPOS_HEAD);
			sched->now = next_failrec_record_ptr->time;
			action = next_failrec_record_ptr->action;
			}
		op_prg_mem_free (failrec_record_ptr);
		}
	sched->sink = OPC_NIL;
	sched->ctx = OPC_NIL;
	}

void
netlab_failrec_schedule_destroy (NetlabFailrecSchedule* sched)
	{
	if (sched == OPC_NIL)
		return;
	if (sched->info_ptr != OPC_NIL)
		{
		op_prg_list_free (sched->info_ptr->failrec_list_ptr);
		op_prg_mem_free (sched->info_ptr->failrec_list_ptr);
		op_prg_mem_free (sched->info_ptr);
		}
	if (sched->failed_links_list_ptr != OPC_NIL)
		{
		op_prg_list_free (sched->failed_links_list_ptr);
		op_prg_mem_free (sched->failed_links_list_ptr);
		}
	op_prg_mem_free (sched);
	}
