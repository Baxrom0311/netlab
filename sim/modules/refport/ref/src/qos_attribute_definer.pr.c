/* PROVENANCE: the reference's own process model ip/qos_attribute_definer.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m qos_attribute_definer -mod_dirs C:\Users\Docker\nlgen_pr
 * (89232 bytes, 2348 lines as generated; sha256 dbb433f3c949ee7e55d6da044ff96a872b73cbed4e60c965baccc8accca56508).
 * The installation ships this model as a .pr.m only. Manifest row: model `qos_attribute_definer` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: qos_attribute_definer.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char qos_attribute_definer_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA3A 6B2AFA3A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <opnet.h>
#include <oms_data_def.h>
#include <oms_pr.h>
#include <oms_qm.h>
#include <ip_qos_notif_log_support.h>
#include <ip_notif_log_support.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <gna_support.h>
#include <rsvp_app_support.h>
#include <rsvp.h>
#include <nato.h>
#include <oms_tan.h>


/* Macros used for RSVP attributes.	*/
#define 		RSVP_DEFAULT_BANDWIDTH		5000;
#define			RSVP_DEFAULT_BUFFER_SIZE	5000;

#define 		RSVP_NUM_DEFAULT_TSPEC		2
#define 		RSVP_DEF_TSPEC				0
#define 		RSVP_SENDER_SPEC_TSPEC		1

/* Internally Callable Procedures */

static void						ip_attr_notification_log_init (void);
static void						ip_attr_invalid_address_in_classification_log_write (const char* addr_str,
									const char* attr_name, Objid attr_objid);
static void 					attr_def_fifo_profiles_info_parse (void);
static void 					attr_def_wfq_profiles_info_parse (void);
static void 					attr_def_priority_queuing_profiles_info_parse (void);
static void 					attr_def_custom_queuing_profiles_info_parse (void);
static void						attr_def_car_profile_parse (const char* category_name);
static void						attr_def_red_parameters_get (const char* name, 
	OmsT_Qm_IP_Queue_Configuration * qconfig_ptr, int q_index, Objid queue_configuration_child_objid);
static void						attr_def_classification_scheme_get (OmsT_Qm_Attributes* qm_info_ptr, 
										int q_index, Objid queue_configuration_child_objid);

/* RSVP Functions prototypes.	*/
static void						attr_def_rsvp_tspec_info_parse (void);
static void						attr_def_rsvp_tspec_parse (Objid tspec_entry_objid);
static void						attr_def_rsvp_profile_no_flow_profile_error (const char * profile_name);
static void						attr_def_rsvp_tspec_default_parse (void);

static void						attr_def_rsvp_profile_info_parse (void);
static void						attr_def_rsvp_profile_parse (Objid profile_entry_objid);
static GnaT_Rsvp_Flowdescr*		attr_def_rsvp_profile_flowspec_parse (Objid flow_spec_objid, const char* profile_name, 
								RsvpT_Style resv_style, Boolean parsing_flowspecs);

static void						gna_attr_definer_error (const char* msg1, const char* msg2, const char* msg3);
static void						attr_def_rsvp_log_init (void);
static void						attr_def_rsvp_profile_num_senders_error (const char * profile_name, int row_number, Boolean from_flow_descr, 
										int num_senders, RsvpT_Style resv_style);
static void						attr_def_rsvp_profile_all_senders_error (const char * profile_name, int row_number, 
										Boolean from_flow_descr);
static void						attr_def_rsvp_profile_invalid_sender_error (const char* sender_name, const char* profile_name, 
										int row_number, Boolean from_flow_descr);


/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Objid	                  		my_objid                                        ;	/* Object identifier of the surrounding module.  */
	Log_Handle	             		ip_attr_conf_log_handle                         ;	/* Simulation log handle for configuration related log messages.  */
	Log_Handle	             		attr_def_rsvp_error_loghndl                     ;	/* RSVP log handle for configuration problems  */
	} qos_attribute_definer_state;

#define my_objid                		op_sv_ptr->my_objid
#define ip_attr_conf_log_handle 		op_sv_ptr->ip_attr_conf_log_handle
#define attr_def_rsvp_error_loghndl		op_sv_ptr->attr_def_rsvp_error_loghndl

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	qos_attribute_definer_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((qos_attribute_definer_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
attr_def_fifo_profiles_info_parse (void)
	{
	Objid	queue_configuration_child_objid;
	Objid	queue_configuration_objid, qc_information_objid;
	Objid	queuing_type_objid;
	char	prof_name [256];
	int		queuing_type_index, num_queuing_types;
	int		max_queue_size;
	OmsT_Qm_Attributes*				qm_attr_ptr = OPC_NIL;
	OmsT_Qm_IP_Queue_Configuration*	qconfig_ptr = OPC_NIL;
	
	/** This function parses the information defined in the compound		**/
	/** attribute "FIFO Profiles". It creates instances of the data type	**/
	/** 'QM Information', allocates	memory for the instances and stores the	**/
	/** parsed information into	them. Finally it registers these  			**/
	/** information chunks into attribute database to provide access to		**/
	/** them for the network objects. The OMS data definition sub-package	**/
	/** is used for registering and accessing the QM Information.			**/					
	FIN (attr_def_fifo_profiles_info_parse ());

	/* Get a handle to the compound attribute "FIFO Profiles".	*/
	op_ima_obj_attr_get (my_objid, "FIFO Profiles", &qc_information_objid);

	/* Determine the number of FIFO profiles.	*/
	num_queuing_types = op_topo_child_count (qc_information_objid, OPC_OBJTYPE_GENERIC);

	/* Go over the list, parse each of them and finally register into	*/
	/* network-wide attribute database.									*/
	for (queuing_type_index = 0; queuing_type_index < num_queuing_types; queuing_type_index ++)
		{
		/* Get a handle to the next row.	*/
		queuing_type_objid = op_topo_child (qc_information_objid, 
			OPC_OBJTYPE_GENERIC, queuing_type_index);	

		/* Get the queuing profile name */
		op_ima_obj_attr_get (queuing_type_objid, "Profile Name", prof_name);

		/* Ignore maximum number of buffered packets on the interface	*/
		/* since only individual queue sizes matter.					*/
		qm_attr_ptr = ip_qos_attributes_create (IpT_Fifo_Pool, 1 /* Q */, 
			(int)OmsC_Buffer_Parent_Limit, OPC_TRUE /*create_queue_config*/);

		qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration[0]; 		
		
		/* Determine the number of queues.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Details", &(queue_configuration_objid));

		/* Get a handle to the queue.	*/
		queue_configuration_child_objid = op_topo_child (queue_configuration_objid,
				OPC_OBJTYPE_GENERIC, 0);

		op_ima_obj_attr_get (queue_configuration_child_objid, "Maximum Queue Size", &max_queue_size);
		qconfig_ptr->max_size = (double) max_queue_size;
		
		/* As there is only one queue for FIFO */
		qconfig_ptr->q_label = qm_attr_ptr->default_queue = 0;
		
		/* Initialize fields, which won't be used.	*/
		qconfig_ptr->weight = 0.0;
		qconfig_ptr->byte_count_number = 0;
        qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
		
		/* Get all the RED parameters and store them in the data structure.	*/
		attr_def_red_parameters_get (prof_name, qconfig_ptr, 0, queue_configuration_child_objid);

		/* Finally register the data into network-wide database by		*/
		/* passing the pointer to the data structure. That makes this	*/
		/* information accesible for all other objects in the network,	*/
		/* whichever needs it; for instance all IP routers.				*/
		oms_data_def_entry_insert ("FIFO Profiles", prof_name, qm_attr_ptr); 
		}

	FOUT;
	}

static void
attr_def_wfq_profiles_info_parse (void)
	{
	Objid		queue_configuration_child_objid;
	Objid		queue_configuration_objid, qc_information_objid;
	Objid		queuing_type_objid;
	char		prof_name [256];
	char		temp_str_llq [256];
	int			num_queues, q_index, num_gen_queues = 0, num_llq = 0;
	int			queuing_type_index, num_queuing_types;
	int			max_queue_size, queue_category;
	Boolean		default_queue_set = OPC_FALSE;	
	List		genq_list, llq_list;
	int*		temp_prio_label;
	int			max_num_packets;
	
	OmsT_Qm_Attributes			 	*qm_attr_ptr = OPC_NIL,
									*qm_llq_attr_ptr = OPC_NIL;
	OmsT_Qm_IP_Queue_Configuration	*qconfig_ptr = OPC_NIL;
	
	/** This function parses the information defined in the compound		**/
	/** attribute "WFQ Profiles". It creates instances of the data type		**/
	/** 'QM Information', allocates	memory for the instances and stores the	**/
	/** parsed information into	them. Finally it registers these  			**/
	/** information chunks into attribute database to provide access to		**/
	/** them for the network objects. The OMS data definition sub-package	**/
	/** is used for registering and accessing the QM Information.			**/							
	FIN (attr_def_wfq_profiles_info_parse ());

	/* Get a handle to the compound attribute "WFQ Profiles".	*/
	op_ima_obj_attr_get (my_objid, "WFQ Profiles", &qc_information_objid);

	/* Determine the number of queuing profiles.	*/
	num_queuing_types = op_topo_child_count (qc_information_objid, OPC_OBJTYPE_GENERIC);

	/* Initialize the temporary lists to hold queue configs */
	op_prg_list_init (&genq_list);
	op_prg_list_init (&llq_list);
	
	/* Go over the list, parse each of them and finally register into	*/
	/* network-wide attribute database.									*/
	for (queuing_type_index = 0; queuing_type_index < num_queuing_types; queuing_type_index ++)
		{
		/* Reset few running variables before parsing a profile */
		qm_llq_attr_ptr = OPC_NIL;
		default_queue_set = OPC_FALSE;
		num_llq = 0;		
		num_gen_queues = 0;
		
		/* Get a handle to the next row.	*/
		queuing_type_objid = op_topo_child (qc_information_objid, OPC_OBJTYPE_GENERIC, queuing_type_index);	

		/* Get the queuing profile name.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Profile Name", prof_name);
		
		/* Determine the number of queues.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Queues Configuration", &(queue_configuration_objid));
		num_queues = op_topo_child_count (queue_configuration_objid, OPC_OBJTYPE_GENERIC);	

		/* Set the maximum number of buffered packet for this interface.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Buffer Capacity", &max_num_packets);
		
		/* Read the information from the attribute and fill the data	*/
		/* structure. Loop through the queues.							*/
		for (q_index = 0; q_index < num_queues; q_index++)
			{
			/* Get a handle to the next row.	*/
			queue_configuration_child_objid = op_topo_child (queue_configuration_objid,
				 OPC_OBJTYPE_GENERIC, q_index);

			/* create a place holder for all attributes */
			qconfig_ptr = ip_qos_queue_config_element_mem_alloc ();			

			/* Get all the attributes of the WFQ information row	*/
			/* and store them in the data structure.				*/
			op_ima_obj_attr_get (queue_configuration_child_objid, "Weight", 
				&(qconfig_ptr->weight));
			
			op_ima_obj_attr_get (queue_configuration_child_objid, 
				"Maximum Queue Size", &max_queue_size);
			qconfig_ptr->max_size = (double) max_queue_size;			
			
			qconfig_ptr->byte_count_number = 0;
			qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
			
			/* Although, this queue is at q_index-th position in user configuration	*/
			/* it may have a different queue index internally, esp. in LLQ setup.	*/
			qconfig_ptr->q_label = q_index;
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Queue Category",
				&queue_category);
			
			/* Check if this queue is a default queue. */
            if ((queue_category != OMSC_LOW_LATENCY_QUEUE) ||
				(queue_category == OMSC_DEFAULT_QUEUE))
                {
				if (num_gen_queues == 0)
					{
					/* Create attributes structure if there is atleast one WFQ.	*/
					/* num_queues may not be the number of WFQs. It is over		*/
					/* written after all iterations.							*/
					qm_attr_ptr = ip_qos_attributes_create (IpT_WFQ_Pool, num_queues, 
						max_num_packets, OPC_FALSE /*create_queue_config*/);
					}
				
                /* Set the default queue if it has not already been set. */
                if ((queue_category == OMSC_DEFAULT_QUEUE) && (!default_queue_set))
                    {
                    qm_attr_ptr->default_queue  = num_gen_queues;
                    default_queue_set = OPC_TRUE;
                    }

				/* Get all the RED parameters and store them in the data structure.	*/
				attr_def_red_parameters_get (prof_name, qconfig_ptr, num_gen_queues, 
					queue_configuration_child_objid);

				/* Get all the classification criteria for this queue.	*/
				attr_def_classification_scheme_get (qm_attr_ptr, num_gen_queues, 
					queue_configuration_child_objid);

				/* Maintain queue configs in a list */
				op_prg_list_insert (&genq_list, qconfig_ptr, OPC_LISTPOS_TAIL);
				
				num_gen_queues ++;
				}
				
            /* Check if this queue is a low latency queue.  */
            if ((queue_category == OMSC_LOW_LATENCY_QUEUE) ||
                (queue_category == OMSC_DEFAULT_AND_LLQ))
                {
				/* If this is the first LLQ encountered, create separate */
				/* place holder to maintain LLQ configuration info.		 */
				if (num_llq == 0)
					{
					strcpy (temp_str_llq, prof_name);
					strcat (temp_str_llq, "_llq");
					
					qm_llq_attr_ptr = ip_qos_attributes_create (IpT_LLQ_Pool, num_queues, 
						max_num_packets, OPC_FALSE /*create_queue_config*/);
					}
				
               /* Set the default queue if it has not already been set. */
                if ((queue_category == OMSC_DEFAULT_AND_LLQ) && (!default_queue_set))
					{
					qm_llq_attr_ptr->default_queue  = num_llq;					
					default_queue_set = OPC_TRUE;
					}
				
				/* Get all the RED parameters and store them in the data structure.	*/
				attr_def_red_parameters_get (temp_str_llq, qconfig_ptr, num_llq, 
					queue_configuration_child_objid);

				/* Get all the classification criteria for this queue.	*/
				attr_def_classification_scheme_get (qm_llq_attr_ptr, num_llq, 
					queue_configuration_child_objid);				
				
				/* Maintain list of LLQ queue configs in a dedicated list */
				op_prg_list_insert (&llq_list, qconfig_ptr, OPC_LISTPOS_TAIL);				

				/* Increment a counter for LLQs */
				num_llq++;				
				}
			}

		if (num_llq)
			{
			/* If there are LLQs configured, update attribute information */			
			qm_llq_attr_ptr->no_queues = num_llq;
			qm_llq_attr_ptr->queue_configuration = (void **) ip_qos_queue_config_mem_alloc (num_llq);

			/* Allocate memory for temporary storage of priority labels.  */   	 
			temp_prio_label = (int *) op_prg_mem_alloc (num_llq * sizeof (int)); 

			/* Transfer the queue configurations to an array from list */
			for (q_index = 0; q_index < num_llq; q_index ++)
				{
				qm_llq_attr_ptr->queue_configuration [q_index] = (OmsT_Qm_IP_Queue_Configuration *)
					op_prg_list_remove (&llq_list, OPC_LISTPOS_HEAD);

				/* Cache the queue_config_ptr. */
				qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration *)
					qm_llq_attr_ptr->queue_configuration [q_index];
					
				/* Store the labels of a queue which will determine its priority	*/
				/* as queues in the LLQ pool will be serviced in PQ fashion.		*/
				temp_prio_label [q_index] = qconfig_ptr->byte_count_number;
								
				/* Set the LLQ weight to zero. */
				qconfig_ptr->weight = 0.0;								
				}
			
			/* Obtain the priority to queue_index mapping. */
			qm_llq_attr_ptr->priority_mapping = ip_qos_pq_priority_mapping_obtain (
				temp_prio_label, num_llq); 

			op_prg_mem_free (temp_prio_label);
			
			/* Register static attribute information about LLQs in a network-wide	*/
			/* database. IP nodes in the network will access this information.		*/
			oms_data_def_entry_insert ("WFQ Queuing Profiles", temp_str_llq, 
				qm_llq_attr_ptr); 
			
			}
		
		if (num_gen_queues)
			{
			/* Process the normal queues, update attribute information */		
			qm_attr_ptr->no_queues = num_gen_queues;
			qm_attr_ptr->queue_configuration = (void**) ip_qos_queue_config_mem_alloc (num_gen_queues);

			/* Transfer the queue configurations to an array from list */		
			for (q_index = 0; q_index < num_gen_queues; q_index ++)
				qm_attr_ptr->queue_configuration [q_index] = (OmsT_Qm_IP_Queue_Configuration *)
					op_prg_list_remove (&genq_list, OPC_LISTPOS_HEAD);

			/* always set Q [0] to be default if not set */
			if (!default_queue_set)
				qm_attr_ptr->default_queue  = 0;
		
			/* Finally register the data into network-wide database by		*/
			/* passing the pointer to the data structure. That makes this	*/
			/* information accesible for all other objects in the network,	*/
			/* whichever needs it; for instance all IP routers.				*/
			oms_data_def_entry_insert ("WFQ Queuing Profiles", prof_name, qm_attr_ptr); 
			}		
		}

	FOUT;
	}

static void
attr_def_mwrr_profiles_info_parse (void)
	{
	Objid		queue_configuration_child_objid;
	Objid		queue_configuration_objid, qc_information_objid;
	Objid		queuing_type_objid;
	char		prof_name [256];
	int			num_queues, q_index;
	int			queuing_type_index, num_queuing_types;
	int			max_queue_size;
	int			queue_category;
	Boolean		default_queue_set = OPC_FALSE;
	OmsT_Qm_IP_Queue_Configuration	*qconfig_ptr = OPC_NIL;
	OmsT_Qm_Attributes			 	*qm_attr_ptr = OPC_NIL;
	
	/** This function parses the information defined in the compound		**/
	/** attribute "MWRR Profiles". It creates instances of the data type	**/
	/** 'QM Information', allocates	memory for the instances and stores the	**/
	/** parsed information into	them. Finally it registers these  			**/
	/** information chunks into attribute database to provide access to		**/
	/** them for the network objects. The OMS data definition sub-package	**/
	/** is used for registering and accessing the QM Information.			**/							
	FIN (attr_def_mwrr_profiles_info_parse ());

	/* Get a handle to the compound attribute "MWRR / MDRR / DWRR Profiles.	*/
	op_ima_obj_attr_get (my_objid, "MWRR / MDRR / DWRR Profiles", &qc_information_objid);

	/* Determine the number of queuing profiles.	*/
	num_queuing_types = op_topo_child_count (qc_information_objid, OPC_OBJTYPE_GENERIC);
	
	/* Go over the list, parse each of them and finally register into	*/
	/* network-wide attribute database.									*/
	for (queuing_type_index = 0; queuing_type_index < num_queuing_types; queuing_type_index ++)
		{
		/* Get a handle to the next row.	*/
		queuing_type_objid = op_topo_child (qc_information_objid, OPC_OBJTYPE_GENERIC, queuing_type_index);	

		/* Get the queuing profile name.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Profile Name", prof_name);
		
		/* Determine the number of queues.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Queues Configuration", &(queue_configuration_objid));
		num_queues = op_topo_child_count (queue_configuration_objid, OPC_OBJTYPE_GENERIC);	

		
		qm_attr_ptr = ip_qos_attributes_create (IpT_MWRR_Pool, num_queues, 
			(int)OmsC_Buffer_Parent_Limit, OPC_TRUE /*create_queue_config*/);

        /* Initialize the temporary default queue to be queue 0. */
		qm_attr_ptr->default_queue = 0;
		default_queue_set = OPC_FALSE;
		
		/* Read the information from the attribute and fill the data	*/
		/* structure. Loop through the queues.							*/
		for (q_index = 0; q_index < num_queues; q_index++)
			{
			/* Get a handle to the next row.	*/
			queue_configuration_child_objid = op_topo_child (queue_configuration_objid,
				 OPC_OBJTYPE_GENERIC, q_index);

			qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration[q_index];            
			
			/* Get all the attributes of the WFQ information row	*/
			/* and store them in the data structure.				*/
			op_ima_obj_attr_get (queue_configuration_child_objid, "Weight", 
				&(qconfig_ptr->weight));
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Maximum Queue Size", 
				&max_queue_size);		
			
			qconfig_ptr->max_size = (double) max_queue_size;			
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Queue Category", 
				&queue_category);
			
			/* Check if this queue is a default queue.                   */
			if (queue_category == OMSC_DEFAULT_QUEUE)
				{
				/* Set the default queue if it has not already been set. */ 
				if (!default_queue_set)
					{
					qm_attr_ptr->default_queue = q_index;
					default_queue_set = OPC_TRUE;
					}
				else
					{
					/* Print a warning message. */
					op_sim_message ("<< Warning >> from MWRR/MDRR/DWRR Profile configuration.", 
						"Multiple Default Queues configured.");
					}
				}
			
			qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
			qconfig_ptr->byte_count_number = 0;
			qconfig_ptr->q_label = q_index;
			
			/* Get all the RED parameters and store them in the data structure.	*/
			attr_def_red_parameters_get (prof_name, qconfig_ptr, q_index, 
				queue_configuration_child_objid);
			
			/* Get all the classification criteria for this queue.	*/
			attr_def_classification_scheme_get (qm_attr_ptr, q_index, 
				queue_configuration_child_objid);
			}

		/* always set Q [0] to be default if not set */
		if (!default_queue_set)
			qm_attr_ptr->default_queue  = 0;
		
		/* Finally register the data into network-wide database by		*/
		/* passing the pointer to the data structure. That makes this	*/
		/* information accesible for all other objects in the network,	*/
		/* whichever needs it; for instance all IP routers.				*/
		oms_data_def_entry_insert ("MWRR Queuing Profiles", prof_name, qm_attr_ptr); 
		
		}

	FOUT;
	}

static void
attr_def_priority_queuing_profiles_info_parse (void)
	{
	Objid		queue_configuration_child_objid;
	Objid		queue_configuration_objid,qc_information_objid;
	Objid		queuing_type_objid;
	char		prof_name [256];
	int			num_queues, q_index;
	int			queuing_type_index, num_queuing_types;
	int			max_queue_size;
	int         queue_category; 
  	int *       temp_prio_label = OPC_NIL; 
	Boolean     default_queue_set = OPC_FALSE;
	
	OmsT_Qm_Attributes*				qm_attr_ptr = OPC_NIL;
	OmsT_Qm_IP_Queue_Configuration* qconfig_ptr = OPC_NIL;	
	
	/** This function parses the information defined in the compound			**/
	/** attribute "Priority Queuing Profiles". It creates instances of the		**/
	/** data type QM Information', allocates memory for the instances and		**/
	/** stores the parsed information into	them. Finally it registers			**/
	/** these information chunks into attribute database to provide access		**/
	/** to them for the network objects. The OMS data definition sub-package	**/
	/** is used for registering and accessing the QM Information.				**/					
	FIN (attr_def_priority_queuing_profiles_info_parse ());

	/* Get a handle to the compound attribute "Priority Queuing Profiles".	*/
	op_ima_obj_attr_get (my_objid, "Priority Queuing Profiles", &qc_information_objid);

	/* Determine the number of queuing schemes.	*/
	num_queuing_types = op_topo_child_count (qc_information_objid, OPC_OBJTYPE_GENERIC);

	/* Go over the list, parse each of them and finally register into	*/
	/* network-wide attribute database.									*/
	for (queuing_type_index = 0; queuing_type_index < num_queuing_types; queuing_type_index ++)
		{
		/* Get a handle to the next row.	*/
		queuing_type_objid = op_topo_child (qc_information_objid, OPC_OBJTYPE_GENERIC, queuing_type_index);	

		/* Get the queuing profile name.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Profile Name", prof_name);
		
		/* Determine the number of queues.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Details", &(queue_configuration_objid));
		num_queues = op_topo_child_count (queue_configuration_objid, OPC_OBJTYPE_GENERIC);	

		/* Allocate memory for temporary storage of priority labels.  */   	 
		temp_prio_label = (int *) op_prg_mem_alloc (num_queues * sizeof (int)); 
		
		/* Ignore maximum number of buffered packets on the interface	*/
		/* since only individual queue sizes matter.					*/
		qm_attr_ptr = ip_qos_attributes_create (IpT_PQ_Pool, num_queues, 
			(int)OmsC_Buffer_Parent_Limit, OPC_TRUE /*create_queue_config*/);

        /* Initialize the temporary default queue to be queue 0. */
		qm_attr_ptr->default_queue = 0;
		default_queue_set = OPC_FALSE;
		
		/* Read the information from the attribute and fill the data	*/
		/* structure. Loop through the queues.							*/
		for (q_index = 0; q_index < num_queues; q_index++)
			{
			/* Get a handle to the next row.	*/
			queue_configuration_child_objid = op_topo_child (queue_configuration_objid,
				 OPC_OBJTYPE_GENERIC, q_index);
            
			qconfig_ptr = (OmsT_Qm_IP_Queue_Configuration*) qm_attr_ptr->queue_configuration[q_index];
			
			/* Get all the attributes of the queuing information row	*/
			/* and store them in the data structure.					*/
			qconfig_ptr->weight = 0.0;
            qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
			
			/* Queue label used for annotation purpose */
			qconfig_ptr->q_label = q_index;
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Priority Label", 
				&temp_prio_label[q_index]);			
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Maximum Queue Size",
				&max_queue_size);
			qconfig_ptr->max_size = (double) max_queue_size;
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Queue Category", 
				&queue_category);
			
			/* Check if this queue is a default queue.                   */
			if ((queue_category == OMSC_DEFAULT_QUEUE) ||
			    (queue_category == OMSC_DEFAULT_AND_LLQ))
				{
				/* Set the default queue if it has not already been set. */ 
				if (!default_queue_set)
					{
					qm_attr_ptr->default_queue = q_index;
					default_queue_set = OPC_TRUE;
					}
				else
					{
					/* Print a warning message. */
					op_sim_message ("<< Warning >> from PQ Profile configuration.", 
						"Multiple Default Queues configured.");
					}
				}
			
			/* Get all the RED parameters and store them in the data structure.	*/
			attr_def_red_parameters_get (prof_name, qconfig_ptr, q_index, queue_configuration_child_objid);

			/* Get all the classification criteria for this queue.	*/
			attr_def_classification_scheme_get (qm_attr_ptr, q_index, queue_configuration_child_objid);
			}

		/* Obtain the priority to queue_index mapping. */
		qm_attr_ptr->priority_mapping = ip_qos_pq_priority_mapping_obtain (temp_prio_label, num_queues); 
		
		/* Free memory allocated for temporary storage of priority labels.  */   	 
		op_prg_mem_free (temp_prio_label);
		
		/* always set Q [0] to be default if not set */
		if (!default_queue_set)
			qm_attr_ptr->default_queue  = 0;
		
		/* Finally register the data into network-wide database by		*/
		/* passing the pointer to the data structure. That makes this	*/
		/* information accesible for all other objects in the network,	*/
		/* whichever needs it; for instance all IP routers.				*/
		oms_data_def_entry_insert ("Priority Queuing Profiles", prof_name, qm_attr_ptr); 
		}

	FOUT;
	}

static void
attr_def_custom_queuing_profiles_info_parse (void)
	{
	Objid		queue_configuration_child_objid;
	Objid		queue_configuration_objid, qc_information_objid;
	Objid		queuing_type_objid;
	char		prof_name [256];
	char		temp_str_llq [256];
	int			num_queues, q_index, num_gen_queues = 0, num_llq = 0;
	int			queuing_type_index, num_queuing_types;
	int			max_queue_size, queue_category;
	Boolean		default_queue_set = OPC_FALSE;	
	List		genq_list, llq_list;
	int*		temp_prio_label;
	
	OmsT_Qm_Attributes			 	*qm_attr_ptr = OPC_NIL,
									*qm_llq_attr_ptr = OPC_NIL;
	OmsT_Qm_IP_Queue_Configuration	*qconfig_ptr = OPC_NIL;
	
	/** This function parses the information defined in the compound			**/
	/** attribute "Custom Queuing Profiles". It creates instances of the		**/
	/** data type QM Information', allocates memory for the instances and		**/
	/** stores the parsed information into	them. Finally it registers			**/
	/** these information chunks into attribute database to provide access		**/
	/** to them for the network objects. The OMS data definition sub-package	**/
	/** is used for registering and accessing the QM Information.				**/							
	FIN (attr_def_custom_queuing_profiles_info_parse ());

	/* Get a handle to the compound attribute "Custom Queuing Profiles".	*/
	op_ima_obj_attr_get (my_objid, "Custom Queuing Profiles", &qc_information_objid);

	/* Determine the number of queuing schemes.	*/
	num_queuing_types = op_topo_child_count (qc_information_objid, OPC_OBJTYPE_GENERIC);

	/* Initialize the temporary lists to hold queue configs */
	op_prg_list_init (&genq_list);
	op_prg_list_init (&llq_list);
	
	/* Go over the list, parse each of them and finally register into	*/
	/* network-wide attribute database.									*/
	for (queuing_type_index = 0; queuing_type_index < num_queuing_types; queuing_type_index ++)
		{
		/* Reset few running variables before parsing a profile */
		qm_llq_attr_ptr = OPC_NIL;
		default_queue_set = OPC_FALSE;
		num_llq = 0;		
		num_gen_queues = 0;
		
		/* Get a handle to the next row.	*/
		queuing_type_objid = op_topo_child (qc_information_objid, 
			OPC_OBJTYPE_GENERIC, queuing_type_index);	

		/* Get the queuing profile name.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Profile Name", prof_name);
		
		/* Determine the number of queues.	*/
		op_ima_obj_attr_get (queuing_type_objid, "Details", &(queue_configuration_objid));
		num_queues = op_topo_child_count (queue_configuration_objid, OPC_OBJTYPE_GENERIC);	

		/* Read the information from the attribute and fill the data	*/
		/* structure. Loop through the queues.							*/
		for (q_index = 0; q_index < num_queues; q_index++)
			{
			/* Get a handle to the next row.	*/
			queue_configuration_child_objid = op_topo_child (queue_configuration_objid,
				 OPC_OBJTYPE_GENERIC, q_index);
            
			qconfig_ptr = ip_qos_queue_config_element_mem_alloc ();			
			
			/* Get all the attributes of the queuing information row	*/
			/* and store them in the data structure.					*/
			qconfig_ptr->weight = 0.0;
            qconfig_ptr->bandwidth_type = IpC_QoS_BW_Type_Not_Used;
			
			/* Although, this queue is at q_index-th position in user configuration	*/
			/* it may have a different queue index internally, esp. in LLQ setup.	*/
			/* Store the user information for statistic annotation purpose.			*/
			qconfig_ptr->q_label = q_index;
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Byte Count", 
				&(qconfig_ptr->byte_count_number));

			op_ima_obj_attr_get (queue_configuration_child_objid, "Maximum Queue Size",
				&max_queue_size);
			qconfig_ptr->max_size = (double) max_queue_size;
			
			op_ima_obj_attr_get (queue_configuration_child_objid, "Queue Category",
				&queue_category);
			
            if ((queue_category != OMSC_LOW_LATENCY_QUEUE) ||
                (queue_category == OMSC_DEFAULT_QUEUE))
				{
				if (num_gen_queues == 0)
					{
					/* Ignore maximum number of buffered packets on the interface	*/
					/* since only individual queue sizes matter.					*/
					qm_attr_ptr = ip_qos_attributes_create (IpT_CQ_Pool, num_queues, 
						(int)OmsC_Buffer_Parent_Limit, OPC_FALSE /*create_queue_config*/);
					}
				
				/* Check if this queue is a default queue. */
				if ((queue_category == OMSC_DEFAULT_QUEUE) && (!default_queue_set))
					{
					qm_attr_ptr->default_queue  = num_gen_queues;
					default_queue_set = OPC_TRUE;
					}
				
				/* Get all the RED parameters and store them in the data structure.	*/
				attr_def_red_parameters_get (prof_name, qconfig_ptr, num_gen_queues, 
					queue_configuration_child_objid);

				/* Get all the classification criteria for this queue.	*/
				attr_def_classification_scheme_get (qm_attr_ptr, num_gen_queues, 
					queue_configuration_child_objid);

				/* Maintain queue configs in a list */
				op_prg_list_insert (&genq_list, qconfig_ptr, OPC_LISTPOS_TAIL);
				
				num_gen_queues ++;
				}

            /* Check if this queue is a low latency queue.  */
            if ((queue_category == OMSC_LOW_LATENCY_QUEUE) ||
                (queue_category == OMSC_DEFAULT_AND_LLQ))
                {
				/* If this is the first LLQ encountered, create separate */
				/* place holder to maintain LLQ configuration info.		 */
				if (num_llq == 0)
					{
					strcpy (temp_str_llq, prof_name);
					strcat (temp_str_llq, "_llq");
					
					qm_llq_attr_ptr = ip_qos_attributes_create (IpT_LLQ_Pool, num_queues, 
						(int)OmsC_Buffer_Parent_Limit, OPC_FALSE /*create_queue_config*/);
					}
				
               /* Set the default queue if it has not already been set. */
                if ((queue_category == OMSC_DEFAULT_AND_LLQ) && (!default_queue_set))
					{
					qm_llq_attr_ptr->default_queue  = num_llq;					
					default_queue_set = OPC_TRUE;
					}
				
				/* Get all the RED parameters and store them in the data structure.	*/
				attr_def_red_parameters_get (temp_str_llq, qconfig_ptr, num_llq, 
					queue_configuration_child_objid);

				/* Get all the classification criteria for this queue.	*/
				attr_def_classification_scheme_get (qm_llq_attr_ptr, num_llq, 
					queue_configuration_child_objid);				
				
				/* Maintain list of LLQ queue configs in a dedicated list */
				op_prg_list_insert (&llq_list, qconfig_ptr, OPC_LISTPOS_TAIL);				

				/* Increment a counter for LLQs */
				num_llq++;				
				}
			}

		if (num_llq)
			{
			/* If there are LLQs configured */
			
			/* Transfer the queue configurations to an array from list */
			qm_llq_attr_ptr->no_queues = num_llq;
			qm_llq_attr_ptr->queue_configuration = (void **) ip_qos_queue_config_mem_alloc (num_llq);

			/* Allocate memory for temporary storage of priority labels.  */   	 
			temp_prio_label = (int *) op_prg_mem_alloc (num_llq * sizeof (int)); 

			for (q_index = 0; q_index < num_llq; q_index ++)
				{
				qm_llq_attr_ptr->queue_configuration [q_index] = (OmsT_Qm_IP_Queue_Configuration *)
					op_prg_list_remove (&llq_list, OPC_LISTPOS_HEAD);
				
				/* Store the labels of a queue which will determine its priority	*/
				/* as queues in the LLQ pool will be serviced in PQ fashion.		*/
				temp_prio_label [q_index] = ((OmsT_Qm_IP_Queue_Configuration *)
					qm_llq_attr_ptr->queue_configuration [q_index])->byte_count_number;
				}
			
			/* Obtain the priority to queue_index mapping. */
			qm_llq_attr_ptr->priority_mapping = ip_qos_pq_priority_mapping_obtain (
				temp_prio_label, num_llq); 

			op_prg_mem_free (temp_prio_label);
			
			/* Register static attribute information about LLQs in a network-wide	*/
			/* database. IP nodes in the network will access this information.		*/
			oms_data_def_entry_insert ("Custom Queuing Profiles", temp_str_llq, 
				qm_llq_attr_ptr); 
			
			}
		
		/* Process the normal queues */
		/* Transfer the queue configurations to an array from list */
		qm_attr_ptr->no_queues = num_gen_queues;
		qm_attr_ptr->queue_configuration = (void**) ip_qos_queue_config_mem_alloc (num_gen_queues);

		for (q_index = 0; q_index < num_gen_queues; q_index ++)
			qm_attr_ptr->queue_configuration [q_index] = (OmsT_Qm_IP_Queue_Configuration *)
				op_prg_list_remove (&genq_list, OPC_LISTPOS_HEAD);
		
		/* always set Q [0] to be default if not set */
		if (!default_queue_set)
			qm_attr_ptr->default_queue  = 0;
		
		/* Finally register the data into network-wide database by		*/
		/* passing the pointer to the data structure. That makes this	*/
		/* information accesible for all other objects in the network,	*/
		/* whichever needs it; for instance all IP routers.				*/
		oms_data_def_entry_insert ("Custom Queuing Profiles", prof_name, qm_attr_ptr); 
		
		}

	FOUT;
	}

static void
attr_def_red_parameters_get (const char* name, OmsT_Qm_IP_Queue_Configuration * qconfig_ptr, 
	int PRG_ARG_UNUSED (q_index), Objid queue_configuration_child_objid)
	{
	Objid		red_parameters_objid, red_parameters_child_objid;
	int			j, num_drop_probabilities;
	int         minimum_threshold, maximum_threshold;
	Boolean     use_default_mark_probability = OPC_FALSE;
	List*		prob_list_ptr = OPC_NIL;
	char		mark_prob_string[64];

	OmsT_Qm_RED_Queue_Params* red_queue_params_ptr = OPC_NIL;
	OmsT_Qm_RED_Class_Params* red_class_params_ptr = OPC_NIL;
	
	/** Get all the RED parameters and store them in the data structure.	**/
	/** Writes a simulation log if the minimum threshold is superior to the	**/
	/** maximum threshold and set default values.							**/
	FIN (attr_def_red_parameters_get (qconfig_ptr, queue_configuration_child_objid))

	/* Get the RED attribute object identifier.	*/
	op_ima_obj_attr_get (queue_configuration_child_objid, "RED Parameters", 
		&red_parameters_objid);

	red_parameters_child_objid = op_topo_child (red_parameters_objid,
		 OPC_OBJTYPE_GENERIC, 0);

	/* Get all the parameters.	*/
	op_ima_obj_attr_get (red_parameters_child_objid, "RED Status", 
		&(qconfig_ptr->red_status));
	
	if (qconfig_ptr->red_status == OMSC_NO_RED)
		FOUT;
	
	/* Allocate memory to store RED parameters */
	red_queue_params_ptr = ip_qos_red_queue_params_mem_alloc ();

	op_ima_obj_attr_get (red_parameters_child_objid, "Exponential Weight Factor", 
		&(red_queue_params_ptr->exponential_weight_factor));

	op_ima_obj_attr_get (red_parameters_child_objid, "CE Marking", 
		&red_queue_params_ptr->ce_marking);
	
	op_ima_obj_attr_get (red_parameters_child_objid, "Minimum Threshold", 
		&minimum_threshold);

	op_ima_obj_attr_get (red_parameters_child_objid, "Maximum Threshold", 
		&maximum_threshold);

	if (maximum_threshold < minimum_threshold)	
		{
		/* Set the threshold to default values.	*/
		minimum_threshold = 100;
		maximum_threshold = 200;
	
		/* Write a simulation notification to tell that the	*/
		/* RED thresholds have been set to default values.	*/
		rednl_confwarn_threshold_misconfiguration ((char*) name);
		}
		
	op_ima_obj_attr_get (red_parameters_child_objid, "Mark Probability Denominator", 
		&mark_prob_string);
	
	/* Create a list to hold the mark probability for the different discard classes. */
	red_queue_params_ptr->red_class_params_lptr = op_prg_list_create ();
	
	/* The mark probability is a string that specified the drop precedences for		*/
	/* different PHB classes that are contained within the PHB group				*/
	/* parse to string and extract the individual mark probabilities				*/
	prob_list_ptr = op_prg_str_decomp (mark_prob_string, ",");
	
	if (prob_list_ptr != OPC_NIL)
		{
		num_drop_probabilities = op_prg_list_size (prob_list_ptr);
			
		if (num_drop_probabilities > 0)
			{
			/* Use the discard class match property. */
			red_queue_params_ptr->match_property = OmsC_Qm_Discard_Class;
			
			/* Create a class entry for each drop precedence. */
			for (j = 0; j < num_drop_probabilities; j++)
				{
				/* Allocate memory for RED profile. */
				red_class_params_ptr = ip_qos_red_class_params_mem_alloc ();
				
				/* Set the tresholds. */
				red_class_params_ptr->minimum_threshold = minimum_threshold;			
				red_class_params_ptr->maximum_threshold = maximum_threshold;
			
				red_class_params_ptr->mark_probability_denominator = 
					atoi ((char*) op_prg_list_access (prob_list_ptr, j));
			           
				/* Set the discard class match value. */
				red_class_params_ptr->match_value = (OmsT_Qm_Tos) j;
				
				/* Insert the RED class ptr into the RED queue ptr list */
				op_prg_list_insert (red_queue_params_ptr->red_class_params_lptr, 
					red_class_params_ptr, OPC_LISTPOS_TAIL);
				
				}
			}
		else
			{
			use_default_mark_probability = OPC_TRUE;
			}
		
		/* Free the probability list contents and the list ptr	*/
		op_prg_list_free (prob_list_ptr);
		op_prg_mem_free (prob_list_ptr);
		}
	else
		{
		use_default_mark_probability = OPC_TRUE;
		}
	
	if (use_default_mark_probability == OPC_TRUE)
		{
		red_queue_params_ptr->match_property = OmsC_Qm_Ip_Precedence;
		
		/* Allocate memory for RED profile. */
		red_class_params_ptr = ip_qos_red_class_params_mem_alloc ();
						
		/* Set the tresholds. */
		red_class_params_ptr->minimum_threshold = minimum_threshold;			
		red_class_params_ptr->maximum_threshold = maximum_threshold;
		
		/* Match best effort traffic.  */
		red_class_params_ptr->match_value = OmsC_Qm_Best_Effort;
					                    
		/* Insert the RED class ptr into the RED queue ptr list */
		op_prg_list_insert (red_queue_params_ptr->red_class_params_lptr, 
			red_class_params_ptr, OPC_LISTPOS_TAIL);
		}

	/* Store the RED parameters DS in this place holder. */
	qconfig_ptr->red_queue_params_ptr = red_queue_params_ptr;
	
	FOUT;
	}

static void
attr_def_classification_scheme_get (OmsT_Qm_Attributes* qm_attr_ptr, int q_index, Objid queue_configuration_child_objid)
	{
	Objid		classification_scheme_objid, classification_scheme_child_objid;
	int			number_of_schemes, scheme_index;
	char		temp_str [256];	
	OmsT_Qm_Global_Config_Classifier global_classifier_info;
	OmsT_Qm_IP_Classification_Criteria *	classify_scheme;
	
	/** Get classification schemes for one queue. A classification			**/
	/** scheme includes a set of criteria to assign a incoming packet to	**/
	/** this queue. A queue can have one or more classification schemes.	**/
	FIN (attr_def_classification_scheme_get (qm_attr_ptr, q_index, queue_configuration_child_objid));

	/* Get the classification criteria.	*/
	op_ima_obj_attr_get (queue_configuration_child_objid, "Classification Scheme",
			&(classification_scheme_objid));

	/* Get the number of different criteria for each class.	*/
	number_of_schemes = op_topo_child_count (classification_scheme_objid, OPC_OBJTYPE_GENERIC);

	/* Loop through all the classification schemes in each queue.	*/
	for (scheme_index = 0; scheme_index < number_of_schemes; scheme_index ++)
		{
		/* Access a classification scheme for this queue.	*/
		classification_scheme_child_objid = op_topo_child (classification_scheme_objid,
		 		OPC_OBJTYPE_GENERIC, scheme_index);

		/* Allocate memory for all the criteria available for this queue.	*/
		classify_scheme = ip_qos_classify_scheme_mem_alloc();
		global_classifier_info = classify_scheme->classifier_criteria.classifier_definition.global_classifier;
		
		/* Get the protocol criterion.	*/
		op_ima_obj_attr_get (classification_scheme_child_objid, "Protocol", 
				&(global_classifier_info.protocol));

		/* Get the TOS criterion.	*/
		op_ima_obj_attr_get (classification_scheme_child_objid, "ToS", 
				&(global_classifier_info.tos));

		/* Get the source address criterion.	*/
		op_ima_obj_attr_get (classification_scheme_child_objid, "Source Address", temp_str);
		
		if (!strcmp (temp_str, "Unassigned"))
			{
			global_classifier_info.src_ip_range = INETC_ADDR_RANGE_INVALID;
			}
		else
			{
			global_classifier_info.src_ip_range =
				inet_address_range_str_parse (temp_str, InetC_Addr_Family_Unknown);

			/* Check for errors.	*/
			if (!inet_address_range_valid (global_classifier_info.src_ip_range))
				{
				/* Log a warning.	*/
				ip_attr_invalid_address_in_classification_log_write
					(temp_str, "Source Address", classification_scheme_child_objid);
				}
			}
			
		/* Get the destination address criterion.	*/
		op_ima_obj_attr_get (classification_scheme_child_objid, "Destination Address", temp_str);

		if (!strcmp (temp_str, "254.254.254.254"))
			{
			global_classifier_info.dst_ip_range = INETC_ADDR_RANGE_INVALID;
			}
		else
			{
			global_classifier_info.dst_ip_range =
				inet_address_range_str_parse (temp_str, InetC_Addr_Family_Unknown);

			/* Check for errors.	*/
			if (!inet_address_range_valid (global_classifier_info.dst_ip_range))
				{
				/* Log a warning.	*/
				ip_attr_invalid_address_in_classification_log_write
					(temp_str, "Destination Address", classification_scheme_child_objid);
				}
			}
		
		/* Get the source port criterion.	*/
		op_ima_obj_attr_get (classification_scheme_child_objid, "Source Port", 
				&(global_classifier_info.source_port));

		/* Get the destination port criterion.	*/
		op_ima_obj_attr_get (classification_scheme_child_objid, "Destination Port", 
				&(global_classifier_info.dest_port));

		/* Get the incoming interface criterion.	*/
		op_ima_obj_attr_get (classification_scheme_child_objid, "Incoming Interface", 
				&(global_classifier_info.incoming_iface));


		/* Register the queue index for this set of criteria.	*/
		classify_scheme->queue_id = q_index;
		classify_scheme->classifier_criteria.classifier_definition.global_classifier = global_classifier_info;
		classify_scheme->classifier_criteria.classifier_type = OmsC_Qm_Classifier_Global_Config;
		
		/* Insert this set of criteria with the queue id in a list.	*/
		/* This list contains all the information to enqueue a 		*/
		/* packet in a specific queue. If there is no match in this	*/
		/* list the packet will be put in the default queue.		*/
		op_prg_list_insert (&qm_attr_ptr->classification_list, classify_scheme, OPC_LISTPOS_TAIL);
		}

	FOUT;
	}

static void
attr_def_car_profile_parse (const char * PRG_ARG_UNUSED(category_name))
	{
	Objid					car_profiles_objid, car_profiles_child_objid, profile_objid, profile_child_objid;
	Objid					cos_definition_child_objid, cos_definition_objid, rate_limit_child_objid, rate_limit_objid;
	Objid					conforming_traffic_policy_child_objid, conforming_traffic_policy_objid;
	Objid					exceeding_traffic_policy_objid, exceeding_traffic_policy_child_objid;
	int						car_profile_index, num_car_profiles, num_cos, cos_index;
	double                  normal_burst_size, excess_burst_size;
	OmsT_Qm_Car_Profile*	profile_ptr;
	char					temp_str [256];
	int						precedence;
	
	/** This function parses the information defined in the compound	  **/
	/** attribute "CAR Profiles". It creates instances of the data 		  **/
	/** structure 'QM Information', allocates memory for the instances	  **/
	/** and stores the parsed information into them. Finally it registers **/
	/** these  information chunks into attribute database to provide	  **/
	/** access to them for the network objects. The registration to the	  **/
	/** database is done by passing data structure pointers to the		  **/
	/** database to be stored under certain	category and entry names.     **/							
	FIN (attr_def_car_profile_parse (category_name));

	/* Get a handle to the compound attribute CAR Profiles.	*/
	op_ima_obj_attr_get (my_objid, "CAR Profiles", &car_profiles_objid);

	/* Determine the number of CAR Profiles.	*/
	num_car_profiles = op_topo_child_count (car_profiles_objid, OPC_OBJTYPE_GENERIC);

	/* Go over the list, parse each of them and finally register into	*/
	/* network-wide attribute database.									*/
	for (car_profile_index = 0; car_profile_index < num_car_profiles; car_profile_index ++)
		{
		/* Get a handle to the next row.	*/
		car_profiles_child_objid = op_topo_child (car_profiles_objid, OPC_OBJTYPE_GENERIC, car_profile_index);	

		/* Allocate memory to store the info about the current profile.	*/	
		profile_ptr = (OmsT_Qm_Car_Profile *) op_prg_mem_alloc (sizeof (OmsT_Qm_Car_Profile));

		/* Read the information from the attribute and fill the data structure	*/

		/* Get the profile name.	*/
		op_ima_obj_attr_get (car_profiles_child_objid, "Profile Name", temp_str);
		profile_ptr->name = (char *) op_prg_mem_alloc ((strlen(temp_str) + 1) * sizeof (char));
		strcpy (profile_ptr->name, temp_str);

		/* Get the profile.	*/
		op_ima_obj_attr_get (car_profiles_child_objid, "Details", &profile_objid);

		/* Determine the number of COS.	*/
		num_cos = op_topo_child_count (profile_objid, OPC_OBJTYPE_GENERIC);	
		profile_ptr->number_of_cos = num_cos;

		/* Allocate memory for all the COS */
		profile_ptr->cos_definition = (OmsT_Qm_Cos_Definition *) 
			op_prg_mem_alloc (num_cos * sizeof (OmsT_Qm_Cos_Definition));

		/* Read the information from the attribute and fill the data	*/
		/* structure.													*/
		for (cos_index = 0; cos_index < num_cos; cos_index++)
			{
			int	port_num, in_intf;
			OmsT_Qm_Class_Map			class_map;
			OmsT_Qm_Cos_Definition		cos_def;
			OmsT_Qm_Action_Definition 	tmp_action_def;
			OmsT_Qm_Property_Definition match_def = IP_QOS_DEFAULT_PROPERTY;
			
			/* Get a handle to the next row.	*/
			profile_child_objid = op_topo_child (profile_objid, OPC_OBJTYPE_GENERIC, cos_index);

			/* Get the COS definition. A COS (Class of Service) is a set of criteria	*/
			/* to define a class for which a traffic contract is defined.				*/            
			op_ima_obj_attr_get (profile_child_objid, "COS Definition", &(cos_definition_objid));
			cos_definition_child_objid = op_topo_child (cos_definition_objid, OPC_OBJTYPE_GENERIC, 0);

			/* Store match criteria as a class-map. There are 3 different criteriae to match on	*/
			cos_def.classifier_criteria.classifier_type = OmsC_Qm_Classifier_Global_Config;
			class_map.num_of_match_props = 3;
			class_map.property_definition_tbl = (OmsT_Qm_Property_Definition*)
				op_prg_mem_alloc (sizeof (OmsT_Qm_Property_Definition) * 3);
			class_map.match_type = OmsC_Qm_Match_All;
			
			match_def.property =  OmsC_Qm_Type_of_Service;			
			op_ima_obj_attr_get (cos_definition_child_objid, "TOS", &match_def.value.tos);
			class_map.property_definition_tbl [0] = match_def;
			
			match_def.property = OmsC_Qm_Any_Protocol_Port;
			op_ima_obj_attr_get (cos_definition_child_objid, "Application Type", &port_num);
			match_def.value.port_number = (short) port_num;
			class_map.property_definition_tbl [1] = match_def;
			
			match_def.property = OmsC_Qm_Incoming_Interface;
			op_ima_obj_attr_get (cos_definition_child_objid, "Incoming Port", &in_intf);
			match_def.value.incoming_intf = (short) in_intf;
			class_map.property_definition_tbl [2] = match_def;
			
			/* Store the class-map as classifier-criteria */
			cos_def.classifier_criteria.classifier_definition.class_map = class_map;
			profile_ptr->cos_definition [cos_index] = cos_def;
			
			/* Get the rate limit and the burst sizes for this COS.	*/
			op_ima_obj_attr_get (profile_child_objid, "Rate Limit", &(rate_limit_objid));
			rate_limit_child_objid = op_topo_child (rate_limit_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get (rate_limit_child_objid, "Average Rate", &cos_def.average_rate);
			
			op_ima_obj_attr_get (rate_limit_child_objid, "Normal Burst Size", &normal_burst_size);
			cos_def.normal_burst_size = (int) normal_burst_size;
			
            op_ima_obj_attr_get (rate_limit_child_objid, "Excess Burst Size", &excess_burst_size);
		    cos_def.excess_burst_size = (int) excess_burst_size;
			
			/* Get the policy related to conforming traffic (IP precedence setting, action).	*/
			op_ima_obj_attr_get (profile_child_objid, "Conforming Traffic Policy", &(conforming_traffic_policy_objid));
			conforming_traffic_policy_child_objid = op_topo_child (conforming_traffic_policy_objid, OPC_OBJTYPE_GENERIC, 0);

			op_ima_obj_attr_get (conforming_traffic_policy_child_objid, "Set Precedence", 
				&precedence);
			tmp_action_def.set_property.property  = OmsC_Qm_Ip_Precedence;
			tmp_action_def.set_property.value.tos = (OmsT_Qm_Tos) precedence;
				
			op_ima_obj_attr_get (conforming_traffic_policy_child_objid, "Action", 
				&tmp_action_def.action);
			cos_def.action_definition_table [OmsC_Rate_Limit_Conform] = tmp_action_def;
											 
			/* Get the policy related to exceeding traffic (IP precedence setting, action).	*/			
			op_ima_obj_attr_get (profile_child_objid, "Exceeding Traffic Policy", &(exceeding_traffic_policy_objid));
			exceeding_traffic_policy_child_objid = op_topo_child (exceeding_traffic_policy_objid, OPC_OBJTYPE_GENERIC, 0);
			
			op_ima_obj_attr_get (exceeding_traffic_policy_child_objid, "Set Precedence", 
				&precedence);
			tmp_action_def.set_property.property  = OmsC_Qm_Ip_Precedence;
			tmp_action_def.set_property.value.tos =  (OmsT_Qm_Tos) precedence;
			
			op_ima_obj_attr_get (exceeding_traffic_policy_child_objid, "Action", 
				&tmp_action_def.action);		
			cos_def.action_definition_table [OmsC_Rate_Limit_Exceed] = tmp_action_def;
											 
			profile_ptr->cos_definition[cos_index] = cos_def;
			}

		/* Finally register the data into network-wide database by		*/
		/* passing the pointer to the data structure. That makes this	*/
		/* information accessible for all other objects in the network,	*/
		/* whichever needs it; for instance all IP routers.				*/
		oms_data_def_entry_insert ("CAR Profiles", profile_ptr->name, profile_ptr); 
		}

	FOUT;
	}


static void
ip_attr_notification_log_init (void)
    {
    int				ip_attr_conf_log_limit    = 64;
    static Boolean	ip_attr_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by other functions to log messages.		**/
    FIN (ip_attr_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (ip_attr_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		ip_attr_notif_log_initialized = OPC_TRUE;

		/* If present, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (IPC_CONF_LOG_LIMIT))
			op_ima_sim_attr_get (OPC_IMA_INTEGER, IPC_CONF_LOG_LIMIT, &ip_attr_conf_log_limit);

		/* Configuration related notification handles.			*/
		ip_attr_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"IP", "Setup", ip_attr_conf_log_limit);
		}

    FOUT;
    }

static void
ip_attr_invalid_address_in_classification_log_write (const char* addr_str,
	const char* attr_name, Objid attr_objid)
	{
	Objid			top_level_attr_objid;
	char			top_level_attr_name [128];

	/** Writes a log message warning the user that the string	**/
	/** specified under the Source or Destination address		**/
	/** attribute under the classification scheme is invalid.	**/

	FIN (ip_attr_invalid_address_in_classification_log_write (addr_str, attr_name, attr_objid));

	/* Get the name of the top level attribute of the given attribute.	*/
	top_level_attr_objid = oms_tan_top_level_attribute_objid_get (attr_objid);
	op_ima_obj_attr_get (top_level_attr_objid, "name", top_level_attr_name);

	op_prg_log_entry_write (ip_attr_conf_log_handle,
		"WARNING(s):\n"
		"1. The string specified under the \"%s\" attribute\n"
		"   in the classification scheme configuration of\n"
		"   one of the queues under the \"%s\"\n"
		"   attribute of the global QoS configuration object\n"
		"   is invalid. The string \"%s\" is not\n"
		"   a valid representation of an address prefix.\n"
		"\n"
		"SUGGESTION(S):\n"
		"1. Specify a valid address prefix in the above field.\n"
		"   The expected format is described in the corresponding\n"
		"   attribute comments.\n"
		"2. Use the 'Find Next' feature in the 'Edit Attributes'\n"
		"   dialog box if you have trouble locating the row\n"
		"   with the misconfigured attribute.\n"
		"\n"
		"RESULT(S):\n"
		"1. This attribute will be assumed to have been set to\n"
		"   'Unassigned'.\n", attr_name, top_level_attr_name, addr_str);

	FOUT;
	}
		

/**		RSVP-specific functions    **/

static void
attr_def_rsvp_tspec_info_parse (void)
	{
	Objid						tspec_objid, tspec_entry_objid;
	int							num_tspec, tspec_index;

	/** This function parses the information defined in the compound	  	**/
	/** attribute "RSVP Traffic Spec". It creates instances of the data  	**/
	/** structure 'GnaT_Rsvp_Profile_Tspec', allocates memory for the   	**/
	/** instances and stores the parsed information. Finally it registers	**/
	/** these  information into attribute database to provide access to 	**/
	/** them for the network objects. The registration  to the database is	**/
	/** done by passing	data structure pointers to the  database to be  	**/
	/** stored under certain category and entry names.     					**/	
	FIN (attr_def_rsvp_tspec_info_parse (void));

	/* Get a handle to the compound attribute RSVP Profiles.	*/
	op_ima_obj_attr_get (my_objid, "RSVP Flow Specification", &tspec_objid);

    /* Configure default parameters. */
	attr_def_rsvp_tspec_default_parse ();

	/* Determine the number of tspec. 	*/
	num_tspec = op_topo_child_count (tspec_objid, OPC_OBJTYPE_GENERIC);
	if (num_tspec > 0)
		{
		/** Some RSVP profiles were configured.	**/

		/* Initialize log message handle.	*/
		attr_def_rsvp_log_init ();
		}

	/* Go over the list, parse each of the tspec and finally 	*/
	/* register into network-wide attribute database.			*/
	for (tspec_index = 0; tspec_index < num_tspec; tspec_index++)
		{
		/* Get a handle to the row ( = one RSVP flow spec).	*/
		tspec_entry_objid = op_topo_child (tspec_objid, OPC_OBJTYPE_GENERIC, tspec_index);	

		/* Parse the traffic specs and register it into network-wide attribute database.	*/
		attr_def_rsvp_tspec_parse (tspec_entry_objid);
		}

	FOUT;
	}			


static void
attr_def_rsvp_tspec_parse (Objid tspec_entry_objid)
	{
	char						temp_str [256];
	GnaT_Rsvp_Profile_Tspec*	tspec_params_ptr;

	/** Allocates memory for RSVP profile and parses profile parameters.	**/
	FIN (attr_def_rsvp_tspec_parse (tspec_entry_objid));

	/* Allocate memory to store Tspec definition.	*/
	tspec_params_ptr = (GnaT_Rsvp_Profile_Tspec *) op_prg_mem_alloc (sizeof (GnaT_Rsvp_Profile_Tspec));

	/* Allocate memory to store Tspec definition.	*/
	tspec_params_ptr->tspec_ptr = (RsvpT_Tspec *) op_prg_mem_alloc (sizeof (RsvpT_Tspec));

	if ((tspec_params_ptr == OPC_NIL) || (tspec_params_ptr->tspec_ptr == OPC_NIL))
		{
		/* Memory allocation failed, abort the simulation.	*/
		gna_attr_definer_error ("Unable to allocate memory for RSVP Tspec Profile.", OPC_NIL, OPC_NIL);
		}

	op_ima_obj_attr_get (tspec_entry_objid, "Name", temp_str);
		
	tspec_params_ptr->tspec_name = (char *) op_prg_mem_alloc ((strlen (temp_str) + 1) * sizeof (char));
	strcpy (tspec_params_ptr->tspec_name, temp_str);
		
	/* Obtain the threshold and reservation style. */
	op_ima_obj_attr_get (tspec_entry_objid, "Bandwidth",   &(tspec_params_ptr->tspec_ptr->bucket_rate));
	op_ima_obj_attr_get (tspec_entry_objid, "Buffer Size", &(tspec_params_ptr->tspec_ptr->bucket_size));

	/* Finally register the data into network-wide database by	*/
	/* passing the pointer to the data structure. 				*/
	oms_data_def_entry_insert ("RSVP Flow Specification", tspec_params_ptr->tspec_name, tspec_params_ptr); 

	FOUT;
	}


static void
attr_def_rsvp_tspec_default_parse ()
	{
	GnaT_Rsvp_Profile_Tspec*	tspec_params_ptr;
	int							index;

	/** Allocates memory for RSVP traffic specification profile and parses it.	**/
	FIN (attr_def_rsvp_tspec_default_parse (void));

	for (index = 0; index < RSVP_NUM_DEFAULT_TSPEC; index ++)
		{
		/* Allocate memory to store Tspec definition.	*/
		tspec_params_ptr = (GnaT_Rsvp_Profile_Tspec *) op_prg_mem_alloc (sizeof (GnaT_Rsvp_Profile_Tspec));

		/* Allocate memory to store Tspec definition.	*/
		tspec_params_ptr->tspec_ptr = (RsvpT_Tspec *) op_prg_mem_alloc (sizeof (RsvpT_Tspec));

		if ((tspec_params_ptr == OPC_NIL) || (tspec_params_ptr->tspec_ptr == OPC_NIL))
			{
			/* Memory allocation failed, abort the simulation.	*/
			gna_attr_definer_error ("Unable to allocate memory for RSVP Tspec Profile.", OPC_NIL, OPC_NIL);
			}
		switch (index)
			{
			case (RSVP_DEF_TSPEC):
				{
				tspec_params_ptr->tspec_name = (char *) op_prg_mem_alloc ((strlen ("Tspec_Std_Dft") + 1) * sizeof (char));
				strcpy (tspec_params_ptr->tspec_name, "Tspec_Std_Dft");
				tspec_params_ptr->tspec_ptr->bucket_rate = RSVP_DEFAULT_BANDWIDTH;
				tspec_params_ptr->tspec_ptr->bucket_size = RSVP_DEFAULT_BUFFER_SIZE;
				break;
				}
			case (RSVP_SENDER_SPEC_TSPEC):
				{
				tspec_params_ptr->tspec_name = (char *) op_prg_mem_alloc ((strlen ("Sender_Based_Std_Dft") + 1) * sizeof (char));
				strcpy (tspec_params_ptr->tspec_name, "Sender_Based_Std_Dft");
				tspec_params_ptr->tspec_ptr->bucket_rate	= RSVP_TSPEC_FROM_PATH_MSG;
				tspec_params_ptr->tspec_ptr->bucket_size	= RSVP_TSPEC_FROM_PATH_MSG;
				break;
				}
			default:
				break;
			}

		/* Finally register the data into network-wide database by	*/
		/* passing the pointer to the data structure. 				*/
		oms_data_def_entry_insert ("RSVP Flow Specification", tspec_params_ptr->tspec_name, tspec_params_ptr); 
		}

	FOUT;
	}


static void
attr_def_rsvp_profile_info_parse (void)
	{
	Objid		profile_objid, profile_entry_objid;
	int			num_profiles, profile_index;

	/** This function parses the information defined in the compound	  	**/
	/** attribute "RSVP Profiles". It creates instances of the data  		**/
	/** structure 'GnaT_Rsvp_Profile_Params', allocates memory for the   	**/
	/** instances and stores the parsed information. Finally it registers	**/
	/** these  information into attribute database to provide access to 	**/
	/** them for the network objects. The registration  to the database is	**/
	/** done by passing	data structure pointers to the  database to be  	**/
	/** stored under certain category and entry names.     					**/	
	FIN (attr_def_rsvp_profile_info_parse (void));

	/* Get a handle to the compound attribute RSVP Profiles.	*/
	op_ima_obj_attr_get (my_objid, "RSVP Profiles", &profile_objid);

	/* Determine the number of profiles. 						*/
	num_profiles = op_topo_child_count (profile_objid, OPC_OBJTYPE_GENERIC);

	/* Go over the list, parse each of the profile and finally 	*/
	/* register into network-wide attribute database.			*/
	for (profile_index = 0; profile_index < num_profiles; profile_index++)
		{
		/* Get a handle to the row ( = one RSVP Profile).	*/
		profile_entry_objid = op_topo_child (profile_objid, OPC_OBJTYPE_GENERIC, profile_index);	

		/* Parse the profile and register it into network-wide attribute database.	*/
		attr_def_rsvp_profile_parse (profile_entry_objid);
		}

	FOUT;
	}			


static void
attr_def_rsvp_profile_parse (Objid profile_entry_objid)
	{
	Objid						flow_spec_objid, flow_spec_row_objid, retry_objid;
	Objid						retry_policy_objid, retry_flow_spec_objid, retry_flow_spec_row_objid;
	char						temp_str [256];
	GnaT_Rsvp_Profile_Params*	profile_params_ptr;

	/** Allocates memory for RSVP profile and parses profile parameters.	**/
	FIN (attr_def_rsvp_profile_parse (profile_entry_objid));

	/* Allocate memory to store Profile definition.	*/
	profile_params_ptr = (GnaT_Rsvp_Profile_Params *) op_prg_mem_alloc (sizeof (GnaT_Rsvp_Profile_Params));
	if (profile_params_ptr == OPC_NIL)
		{
		/* Memory allocation failed, abort the simulation.	*/
		gna_attr_definer_error ("Unable to allocate memory for RSVP Profile.", OPC_NIL, OPC_NIL);
		}

	/* Get profile name. 	*/
	op_ima_obj_attr_get (profile_entry_objid, "Profile Name", temp_str);
	profile_params_ptr->profile_name = (char *) op_prg_mem_alloc ((strlen (temp_str) + 1) * sizeof (char));
	strcpy (profile_params_ptr->profile_name, temp_str);
		
	/* Obtain the threshold and reservation style. */
	op_ima_obj_attr_get (profile_entry_objid, "Threshold", &(profile_params_ptr->threshold));
	op_ima_obj_attr_get (profile_entry_objid, "Reservation Style", &(profile_params_ptr->resv_style));

	/* Get a handle to the compound attribute Reservation Parameters.	*/
	op_ima_obj_attr_get (profile_entry_objid, "Reservation Parameters", &flow_spec_objid);

	/* Get a handle to the row in Reservation parameters.	*/
	flow_spec_row_objid = op_topo_child (flow_spec_objid, OPC_OBJTYPE_GENERIC, 0);	

	/* Parse each flow descriptor defined in Flow specification.	*/
	profile_params_ptr->flowdescr_ptr = attr_def_rsvp_profile_flowspec_parse (flow_spec_row_objid, 
		profile_params_ptr->profile_name, (RsvpT_Style)profile_params_ptr->resv_style, OPC_TRUE);

	/* Get a handle to the compound attribute Retry Policy.		*/
	op_ima_obj_attr_get (profile_entry_objid, "Retry Policy", &retry_policy_objid);

	/* Get a handle to the row.	There is just one row.	*/
	retry_objid = op_topo_child (retry_policy_objid, OPC_OBJTYPE_GENERIC, 0);	

	/* Get a handle to compound attribute Retry Policy.	*/
	op_ima_obj_attr_get (retry_objid, "Retry", &(profile_params_ptr->retry_policy));

	/** Read retry policy information only if retry is enabled.		**/
	if (profile_params_ptr->retry_policy == OPC_TRUE)
		{
		/** Retry attributes were defined.	**/

		/* Find retry timer.	*/
		op_ima_obj_attr_get (retry_objid, "Retry Timer", &profile_params_ptr->retry_timer);

		/* Get a handle to compound attribute Retry Flow Specification.	*/
		op_ima_obj_attr_get (retry_objid, "Reservation Parameters", &retry_flow_spec_objid);

		/* Get a handle to the Flowspec parameters.	*/
		retry_flow_spec_row_objid = op_topo_child (retry_flow_spec_objid, OPC_OBJTYPE_GENERIC, 0);

		/* Parse Retry Flowspec Parameters.	*/ 
		profile_params_ptr->retry_flowdescr_ptr = attr_def_rsvp_profile_flowspec_parse (retry_flow_spec_row_objid,
			profile_params_ptr->profile_name, (RsvpT_Style)profile_params_ptr->resv_style, OPC_FALSE);
		}
	else
		{
		/** Retries will not be attempted. Indicate it setting the retry flow descriptor to OPC_NIL.	**/
		profile_params_ptr->retry_flowdescr_ptr = OPC_NIL;
		}

	/* Finally register the data into network-wide database by	*/
	/* passing the pointer to the data structure. 				*/
	oms_data_def_entry_insert ("RSVP Profiles", profile_params_ptr->profile_name, profile_params_ptr); 

	FOUT;
	}


static GnaT_Rsvp_Flowdescr*
attr_def_rsvp_profile_flowspec_parse (Objid flow_spec_objid, const char* profile_name, RsvpT_Style resv_style, 
	Boolean parsing_flowspecs)
	{
	Objid							sender_list_objid, sender_objid;
	Objid							sender_node_objid;
	int								num_senders, sender_index;
	GnaT_Rsvp_Flowdescr*			flow_descr_ptr;
	GnaT_Rsvp_Profile_Tspec*		tspec_defs_ptr;
	char							temp_sender_str [256];
	char							tspec_name_str [256];
	Objid							my_subnet_id;
	Objid							own_node_objid;
	int*							sender_objid_ptr;

	/** Parse each flow descriptor specified in the interface.	**/
	/** This function is called when Flow descriptor and Retry 	**/
	/** Flow Descriptor are parsed.								**/
	FIN (attr_def_rsvp_profile_flowspec_parse (flow_spec_objid, profile_name, resv_style, parsing_flowspecs));

	/* Determine the object ID of the node.	*/
	own_node_objid = op_topo_parent (my_objid);

	/* Determine the object identifier of the surrounding subnet.	*/
	my_subnet_id = op_topo_parent (own_node_objid);

	/* Allocate memory for flow descriptor.	*/
	flow_descr_ptr = (GnaT_Rsvp_Flowdescr *) op_prg_mem_alloc (sizeof (GnaT_Rsvp_Flowdescr));

	/* If the memory allocation failed, write an error and abort the simulation.	*/
	if (flow_descr_ptr == OPC_NIL)
		{
		gna_attr_definer_error ("Unable to allocate memory for RSVP Profile", OPC_NIL, OPC_NIL);
		}	

	/* Get Flow Descriptor.	*/
	op_ima_obj_attr_get (flow_spec_objid, "Flow Description", tspec_name_str);

	if ((strcmp (tspec_name_str, "Specified by Sender") == 0))
		{
		/* The parameters were specified to be sender defined (for reservations).	*/

		/* Set the profile to be sender based.		*/
		/* Get a pointer to sender based values.	*/ 
		tspec_defs_ptr = (GnaT_Rsvp_Profile_Tspec *) oms_data_def_entry_access ("RSVP Flow Specification",
																				"Sender_Based_Std_Dft");

		/* Set traffic specification in reservation parameters DS.	*/
		flow_descr_ptr->tspec_ptr = tspec_defs_ptr->tspec_ptr;	
		}
	else
		{
		/* Search the database to find a flow with this name.	*/
		/* Find the matching profile in the profile database.	*/
		tspec_defs_ptr = (GnaT_Rsvp_Profile_Tspec *) oms_data_def_entry_access ("RSVP Flow Specification",
																				tspec_name_str);

		if (tspec_defs_ptr != OPC_NIL)
			{
			/** Corresponding TSPEC has been defined.					**/

			/* Set traffic specification in reservation parameters DS.	*/
			flow_descr_ptr->tspec_ptr = tspec_defs_ptr->tspec_ptr;
			}
		else
			{
			/** No TSPEC with the specified name has been defined.		**/

			/* Set parameters to be the default and write log message.	 */
			attr_def_rsvp_profile_no_flow_profile_error (tspec_name_str);
	
			/* The parameters were specified to be keep the value from the reservation (Hold).	*/

			/* Set the profile to be sender based.		*/
			/* Get a pointer to sender based values.	*/ 
			tspec_defs_ptr = (GnaT_Rsvp_Profile_Tspec *) oms_data_def_entry_access ("RSVP Flow Specification",
																				"Tspec_Std_Dft");	

			/* Set traffic specification in reservation parameters DS.	*/
			flow_descr_ptr->tspec_ptr = tspec_defs_ptr->tspec_ptr;	
			}
		}

	/** Read each sender.	**/

	/* Create the sender list data structures.	*/
	flow_descr_ptr->sender_objid_list_ptr = op_prg_list_create ();

	/* Get a handle to the compound attribute Senders List.		*/
	op_ima_obj_attr_get (flow_spec_objid, "Sender List", &sender_list_objid);

	/* Find the number of senders.	*/
	num_senders = op_topo_child_count (sender_list_objid, OPC_OBJTYPE_GENERIC);

	/* Make sure that the number of senders is in agreement with the reservation style.	*/
	/* If the style is not wild card, some senders must be specified.					*/
	if ((resv_style != RsvpC_Wild_Card) && (num_senders == 0))
		{
        /* Make sure all senders not there.	*/
		attr_def_rsvp_profile_num_senders_error (profile_name, 0, parsing_flowspecs, 
													num_senders, resv_style);
		}

	/* Read sender name.	*/
	for (sender_index = 0; sender_index < num_senders; sender_index++)
		{
		/* Get a handle to the row.	*/
		sender_objid = op_topo_child (sender_list_objid, OPC_OBJTYPE_GENERIC, sender_index);	

		/* Parse one sender.	*/
		op_ima_obj_attr_get (sender_objid, "Sender", &temp_sender_str);

		/* Make sure that no senders, (except for "Any Sender") are specified for wildcard style.	*/
		if ((sender_index == 0) && (resv_style == RsvpC_Wild_Card))
			{
			if (strcmp(temp_sender_str, "Any Sender") != 0)
				{
				/** The sender specification is not in agreement with the style.	**/

				/* Record that a configuration error has been found.	*/
				attr_def_rsvp_profile_num_senders_error (profile_name, sender_index, parsing_flowspecs, 
															num_senders, resv_style);
				
				/** Allocate memory for sender.	*/
				sender_objid_ptr = (int*) op_prg_mem_alloc (sizeof (int));

				*sender_objid_ptr = RSVP_ANY_SENDER;
				
				/* Insert the sender into the sender list.	*/
				op_prg_list_insert (flow_descr_ptr->sender_objid_list_ptr, sender_objid_ptr, OPC_LISTPOS_TAIL);
		
				break;	
				}
			else if (num_senders > 1)
				{
				/** The sender specification is not in agreement with the style.	**/

				/* Record that a configuration error has been found.	*/
				attr_def_rsvp_profile_num_senders_error (profile_name, sender_index, parsing_flowspecs, 
															num_senders, resv_style);

				/* Set the number fo senders to be 0 (what is expected for the style).	*/
				/** Allocate memory for sender.	*/
				sender_objid_ptr = (int*) op_prg_mem_alloc (sizeof (int));

				*sender_objid_ptr = RSVP_ANY_SENDER;
				
				/* Insert the sender into the sender list.	*/
				op_prg_list_insert (flow_descr_ptr->sender_objid_list_ptr, sender_objid_ptr, OPC_LISTPOS_TAIL);
				
				break;	
				}
			}

		if ((strcmp (temp_sender_str, "Any Sender") == 0) && (sender_index > 0))
			{
			/* Record that a configuration error has been found.	*/
			attr_def_rsvp_profile_all_senders_error (profile_name, sender_index, parsing_flowspecs);

			/* Do not consider this sender.	*/
			continue;
			}
		else
			{
			/** There is no configuration problem.		**/
				
			if ((strcmp (temp_sender_str, "Any Sender") != 0))
				{
				/* Find the object ID of the sender. Using object ID insetead of names	*/
				/* simplifies the process of finding a matching session after a path 	*/
				/* message is received at the node.										*/

				/* Determine if	a heirarchical name has been specified.		*/
				if (oms_tan_name_is_heirachical (temp_sender_str) == OPC_TRUE)
					{
					/* The destination name is heirarchical. Obtain the	*/
					/* object identifier of that node.					*/
					sender_node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, temp_sender_str);
					}
				else
					{
					/* The name is not heirarchical. This mean that the		*/
					/* destination must reside in the surrounding subnet.	*/
            		sender_node_objid = op_id_from_name (my_subnet_id, OPC_OBJTYPE_NDFIX, temp_sender_str);
            		}
				}
			else
				{
				sender_node_objid = RSVP_ANY_SENDER;
				}

			if (sender_node_objid != OPC_OBJID_INVALID)
				{
				/** Allocate memory for sender.	*/
				sender_objid_ptr = (int*) op_prg_mem_alloc (sizeof (int));

				*sender_objid_ptr = sender_node_objid;

				/* Insert the sender into the sender list.	*/
				op_prg_list_insert (flow_descr_ptr->sender_objid_list_ptr, sender_objid_ptr, OPC_LISTPOS_TAIL);
				}
			else
				{
				/** Specifier sender name is invalid (no node in the network has this name).	*/
				
				/* Write a log message.	*/
				attr_def_rsvp_profile_invalid_sender_error (temp_sender_str, profile_name, sender_index, parsing_flowspecs);
				}
			}
		}
	FRET (flow_descr_ptr);
	}


static void
gna_attr_definer_error (const char* msg1, const char* msg2, const char* msg3)
	{
	FIN (gna_attr_definer_error (msg1, msg2, msg3));

	op_sim_end ("Error in RSVP Profile Specification", msg1, msg2, msg3);

	FOUT;
	}


static void
attr_def_rsvp_log_init (void)
	{
	int					rsvp_config_log_limit = 25;

	FIN (attr_def_rsvp_log_init ());
	/** Creates notification log handle	**/

	attr_def_rsvp_error_loghndl = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
		"RSVP", "Model Configuration Error", rsvp_config_log_limit);

	FOUT;
	}


static void
attr_def_rsvp_profile_num_senders_error (const char * profile_name, int row_number, Boolean from_flow_descr, 
	int num_senders, RsvpT_Style resv_style)
	{
	char 			resv_style_str [64];
	char 			flowdescr [64];

	/** This message indicates problems with the number of senders	**/
	/** specified in the RSVP Profile model attribute.				**/
	FIN (attr_def_rsvp_profile_num_senders_error (profile_name, row_number, from_flow_descr, num_senders, 
			resv_style));

	/* Convert the reservation style into printable form	*/
	switch (resv_style)
		{
		case (RsvpC_Wild_Card):
			{
			strcpy (resv_style_str, "Wild Card");
			break;
			}
		case (RsvpC_Shared_Explicit):
			{
			strcpy (resv_style_str, "Shared Explicit");
			break;
			}
		default:
			{
			strcpy (resv_style_str, "Unknown");
			break;
			}
		}

	switch (from_flow_descr)
		{
		case (OPC_TRUE):
			{
			strcpy (flowdescr, "Flow Description");
			break;
			}
		default:
			{
			strcpy (flowdescr, "Retry Flow Description");
			break;
			}
		}

	op_prg_log_entry_write (attr_def_rsvp_error_loghndl,
	"WARNING(s):\n"
	"  The number of senders (%d) for RSVP\n"
	"  in the (%d) row of \"%s\"\n"		
	"  in reservation profile \"%s\"\n"	
	"  is not in agreement with the reservation style, which\n"
	"  was specified to be \"%s\".\n"
	"  \n"
	"ACTION(s):\n"
	"  The simulation will use \"Any Sender\" value,\n"
	"  which will result in attempting to reserve resources\n"
	"  for any sender.\n"
	"  \n"
	"SUGGESTION(s):\n"
	"  Modify \"Sender List\" specification attribute to\n"
	"  contain at least one sender.\n"
	"  If the reservation style is Wild Card, the sender\n"
	"  should be set to \"Any Sender\".\n",
	num_senders, row_number, flowdescr, profile_name, resv_style_str);
	FOUT;
	}


static void
attr_def_rsvp_profile_all_senders_error (const char * profile_name, int row_number, Boolean from_flow_descr)
	{
	char 			flowdescr [64];

	/** This message indicates problems with the number of senders	**/
	/** specified in the RSVP Profile model attribute.				**/
	FIN (attr_def_rsvp_profile_all_flowdescr_error (profile_name, row_number, from_flow_descr));

	switch (from_flow_descr)
		{
		case (OPC_TRUE):
			{
			strcpy (flowdescr, "Flow Description");
			break;
			}
		default:
			{
			strcpy (flowdescr, "Retry Flow Description");
			break;
			}
		}

	op_prg_log_entry_write (attr_def_rsvp_error_loghndl,
	"WARNING(s):\n"
	"  Invalid sender specification. \n"
	"  Sender value \"Any Sender\" can be specified\n"
	"  only in the first row of \"Sender List\".\n"
	"  The value specified in the (%d) row of \"Sender List\"\n"
	"  for \"%s\" of \"%s\" profile is invalid.\n"
	"  \n"
	"ACTION(s):\n"
	"  Sender value \"Any Sender\" will be ignored.\n"
	"  \n"
	"SUGGESTION(s):\n"
	"  Delete \"Any Sender\" value, or insert it into the first row\n"
	"  of \"Sender List\".\n",	
	row_number, flowdescr, profile_name);

	FOUT;
	}


static void
attr_def_rsvp_profile_no_flow_profile_error (const char * profile_name)
	{
	/** This message indicates problems with Flow configuration.	**/
	FIN (attr_def_rsvp_profile_no_flow_profile_error (profile_name));

	op_prg_log_entry_write (attr_def_rsvp_error_loghndl,
	"WARNING(s):\n"
	" No traffic specification profile with the name\n"
	" \"%s\" was defined.\n"
	"\n"
	"ACTION(s):\n"
	" Default parameters with the following values will \n"
	" be used:\n"
	" Bandwidth: 		5,000 bytes/sec\n"
	" Buffer Size: 		5,000 bytes.\n"
	"\n"
	"SUGGESTION(s):\n"
	" Define the \"%s\" traffic specification profile.\n"
	" Traffic profiles are specified using the\n"
	" \"RSVP Flow Specification\" attribute at\n"
	" the QoS Attribute Configuration object.\n",
	 profile_name, profile_name, OPC_NIL);

	FOUT;
	}


static void
attr_def_rsvp_profile_invalid_sender_error (const char* sender_name, const char* profile_name, 
	int row_number, Boolean from_flow_descr)
	{
	const char 	* flowdescr = "";

	/** This message indicates problems the sender specification.			**/
	/** It is printed if an invalid (non-existing sender) was specified.	**/
	FIN (attr_def_rsvp_profile_invalid_sender_error (sender_name, profile_name, row_number,from_flow_descr));

	switch (from_flow_descr)
		{
		case (OPC_TRUE):
			{
			flowdescr = "Flow Description";
			break;
			}
		default:
			{
			flowdescr = "Retry Flow Description";
			break;
			}
		}

	op_prg_log_entry_write (attr_def_rsvp_error_loghndl,
	"WARNING(s):\n"
	"  Invalid sender specification.\n"
	"  Sender with the name \"%s\"\n"
	"  does not exist in the network.\n"
	"  This value was specified at the QoS\n"
	"  Attribute Configuration object,\n"
	"  in the \"%s\"\n"
	"  profile definition,(%d) row\n"
	"  of \"Sender List\" of \"%s\". \n"
	"  \n"
	"ACTION(s):\n"
	"  Sender \"%s\" will be ignored.\n"
	"\n"
	"SUGGESTION(s):\n"
	"  Specify a correct name of a sender\n"
	"  for which a reservation is requested.\n"
	"  If the sender and QoS Configuration object are\n"
	"  in the same subnet, specify the sender using\n"
	"  its \"name\" attribute,\n"
	"  otherwise use sender's full hierarchical name.\n",
	sender_name, profile_name, row_number, flowdescr, sender_name);

	FOUT;
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void qos_attribute_definer (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_qos_attribute_definer_init (int * init_block_ptr);
	void _op_qos_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_qos_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_qos_attribute_definer_alloc (VosT_Obtype, int);
	void _op_qos_attribute_definer_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
qos_attribute_definer (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (qos_attribute_definer ());

		{
		/* Temporary Variables */
		Prohandle						own_prohandle;
		Objid							own_node_objid;
		char							proc_model_name [64];
		OmsT_Pr_Handle					own_process_record_handle;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("qos_attribute_definer")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (parse) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "parse", "qos_attribute_definer [parse enter execs]")
				FSM_PROFILE_SECTION_IN ("qos_attribute_definer [parse enter execs]", state0_enter_exec)
				{
				/* Initialize IP address package */
				ip_address_pkg_initialize ();
				
				/* Obtain commonly used identification information and store them into the 			*/
				/* corresponding state variables.													*/ 
				my_objid       = op_id_self ();
				own_node_objid = op_topo_parent (my_objid);
				own_prohandle  = op_pro_self ();
				op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
				
				/* Register the process model into process registery. The existence of this node	*/
				/* will be checked by IP modules using oms_process_discover and protocol attribute.	*/
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid, my_objid, 
				                                                                      own_prohandle, proc_model_name);
				oms_pr_attr_set (own_process_record_handle,
								"protocol",		OMSC_PR_STRING,		"ip_qos_attribute_object",
								OPC_NIL);
				
				/* Initialize the simulation log handles.	*/
				ip_attr_notification_log_init ();
				
				/* Initialize the QoS package */
				oms_qm_package_init ();
				
				/* Parse the compound attribute "FIFO Profiles", fill the data structures and		*/
				/* register them into network-wide attribute database.								*/
				attr_def_fifo_profiles_info_parse ();
				
				/* Parse the compound attribute "WFQ Profiles", fill the data structures and		*/
				/* register them into network-wide attribute database.								*/
				attr_def_wfq_profiles_info_parse ();
				
				/* Parse the compound attribute "MWRR/MDRR/DWRR Profiles", fill the data 			*/
				/* structures and register them into network-wide attribute database.				*/
				attr_def_mwrr_profiles_info_parse ();
				
				/* Parse the compound attribute "Priority Queuing Profiles", fill the data structures and	*/
				/* register them into network-wide attribute database.										*/
				attr_def_priority_queuing_profiles_info_parse ();
				
				/* Parse the compound attribute "Custom Queuing Profiles", fill the data structures and		*/
				/* register them into network-wide attribute database.										*/
				attr_def_custom_queuing_profiles_info_parse ();
				
				/* Parse the compound attribute "CAR Profiles", fill the data structures and			*/
				/* register them into network-wide attribute database.									*/
				attr_def_car_profile_parse ("CAR Profiles");
				
				/* Parse the compound attribute "RSVP Traffic Specification" , fill the data    	*/
				/* structures and register them into network-wide attribute database. 				*/
				attr_def_rsvp_tspec_info_parse ();
				
				/* Parse the compound attribute "RSVP Profiles" , fill the data structures and   	*/
				/* register them into network-wide attribute database.                              */
				attr_def_rsvp_profile_info_parse ();
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"qos_attribute_definer")


			/** state (parse) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "parse", "qos_attribute_definer [parse exit execs]")
				FSM_PROFILE_SECTION_IN ("qos_attribute_definer [parse exit execs]", state0_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (parse) transition processing **/
			FSM_TRANSIT_MISSING ("parse")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"qos_attribute_definer")
		}
	}




void
_op_qos_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_qos_attribute_definer_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_qos_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__;
#endif

	FIN_MT (_op_qos_attribute_definer_terminate ())

	if (1)
		{

		/* Termination Block */

		BINIT
		{
		
		}

		/* End of Termination Block */

		}
	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_qos_attribute_definer_svar function. */
#undef my_objid
#undef ip_attr_conf_log_handle
#undef attr_def_rsvp_error_loghndl

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_qos_attribute_definer_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_qos_attribute_definer_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (qos_attribute_definer)",
		sizeof (qos_attribute_definer_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_qos_attribute_definer_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	qos_attribute_definer_state * ptr;
	FIN_MT (_op_qos_attribute_definer_alloc (obtype))

	ptr = (qos_attribute_definer_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "qos_attribute_definer [parse enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_qos_attribute_definer_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	qos_attribute_definer_state		*prs_ptr;

	FIN_MT (_op_qos_attribute_definer_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (qos_attribute_definer_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("ip_attr_conf_log_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_attr_conf_log_handle);
		FOUT
		}
	if (strcmp ("attr_def_rsvp_error_loghndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->attr_def_rsvp_error_loghndl);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

