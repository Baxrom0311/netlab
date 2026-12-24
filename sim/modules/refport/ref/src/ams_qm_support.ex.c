/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_qm_support.ex.c (24586 bytes, 759 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_qm_support.ex.c */
/* C file for ATM Model Suite support functions strictly for the usage of OMS package */


/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/***** Includes *****/
#include <opnet.h>
#include <stdlib.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_aal_interfaces.h>
#include <ams_pk_support.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ams_atm_address_support.h>
#include <pnni_sig_support_dtypes.h>
#include <pnni_rte_ptypes.h>

/***** External Globals *****/

/***** Constants *****/

/***** Macros *****/
/* Macros for maximum double and integer constants */
#define ATMC_MAX_INT_VALUE 2147483647
#define ATMC_DBL_MAX_INT_VALUE  (double) (ATMC_MAX_INT_VALUE)


/***** Typedefs *****/

/***** Procdecs *****/

/*** Diagnostic procedures ***/

/*** External Procedures  ***/

/***** Base Globals *****/

/***** Procedures *****/

/* Functions used for replacing ATM buffers with oms buffers */
ATMC_EXPORT OmsT_Qm_Info*
ams_qm_info_assign (int PRG_ARG_UNUSED (interface_row_index), double speed, 
	OmsT_Qm_Info * qm_info, OmsT_Buffer_Pool_Handle PRG_ARG_UNUSED (buffer_pool_handle))
	{
	
	/** This is a dummy function which is being called to  **/
	/** comply with the generality of the structure. Most  **/
	/** of the fields are initialized at a later stage.    **/
	/** This function is ATM specific.					   **/
	FIN (ams_qm_info_assign (interface_row_index, speed, qm_info, buffer_pool_handle));

	/* Speed is the data rate of the link connected  */
	/* to this ATM port.                             */
	qm_info->service_rate = speed;
	
	/* Set the max buffer size to be zero            */
	/* This will be set once we determine the total  */
	/* number of cells that can be held at this port */
	qm_info->max_buffer_size = 0.0;
	
	/* Return the initialized structure.	*/				
	FRET (qm_info);
	}

ATMC_EXPORT OmsT_Qm_Queue_Pool*
ams_qm_queue_pool_create (OmsT_Qm_Info * qm_info) 
	{	
	OmsT_Qm_Queue_Pool* queue_pool_ptr = OPC_NIL;

	/** Create a queue pool and populate its members */
	FIN (ams_qm_queue_pool_create (qm_info));
	
	/* Create a queue pool */
	queue_pool_ptr = oms_qm_support_queue_pool_mem_alloc ();
 	queue_pool_ptr->queue_processing_scheme = qm_info->queue_processing_scheme; 
	queue_pool_ptr->attributes_ptr = OPC_NIL;
	queue_pool_ptr->buffer_pool_handle = qm_info->buffer_pool_handle;
	queue_pool_ptr->qmgmt_info_ptr = qm_info;
	queue_pool_ptr->qscheme_vars_ptr = OPC_NIL;

	/* Currently there are 2 WRR specific variables per pool. These are */
	/* initialized over here. eventually they need to be init from the  */
	/* oms package.                                                     */
	queue_pool_ptr->queue_to_service = OMSC_UNASSIGNED;
	
	queue_pool_ptr->queue_counter_sum = 0.0;
	queue_pool_ptr->queue_weight_sum = 0.0;

	/* Queues will be created only if needed. It could be the case that */
	/* sub-pools are created in place.                                  */
	/* Creation of queues will take place outside this function.        */

	FRET (queue_pool_ptr);
	}

ATMC_EXPORT void
ams_qm_qpool_array_create (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* mother_pool_ptr, int no_subpools) 
	{	
	int 	            subpool_index;	
	OmsT_Buffer_Create	status;
	OmsT_Qm_Queue_Pool* pool_ptr = OPC_NIL;

	/** Create the specified number of subpools and init them */
	FIN (ams_qm_qpool_array_create (qm_info, mother_pool_ptr, no_subpools));
	
	/* Create the subpools */
	oms_qm_support_qpool_array_create (mother_pool_ptr, no_subpools);
	
	/* Init the pools      */
	for (subpool_index = 0; subpool_index < no_subpools; subpool_index++)
		{
		/* Create and store the pool in mother pool */
		pool_ptr = oms_qm_support_queue_pool_mem_alloc ();
		mother_pool_ptr->queue_pool_parray [subpool_index] = pool_ptr;	
		
		pool_ptr->parent_queue_pool_ptr = mother_pool_ptr;
		pool_ptr->queue_processing_scheme = OmsC_Qm_No_Queuing;
		pool_ptr->attributes_ptr = OPC_NIL;

		pool_ptr->buffer_pool_handle = oms_buffer_pk_subpool_create (
			qm_info->buffer_pool_handle,
			(int)OmsC_Buffer_Parent_Limit, (int)OmsC_Buffer_Parent_Limit,
			(OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL,
			OPC_NIL, OPC_NIL, qm_info, &status);
		
		if (status != OmsC_Buffer_Create_Success)
			op_sim_end ("Unable to create buffer sub-pool", "", "", "");
		
		pool_ptr->qmgmt_info_ptr = qm_info;

		/* Currently there are 2 WRR specific variables per pool. These are */
		/* initialized over here.                                           */
		pool_ptr->queue_to_service = OMSC_UNASSIGNED;
		
		pool_ptr->queue_counter_sum = 0.0;
		pool_ptr->queue_weight_sum = 0.0;

		/* Initialize the qscheme specific variables for the sub pool       */
		/* depending upon the qscheme of its parent                         */
		if (OMS_QSCHEME_VARS_CREATE_FUNC (mother_pool_ptr->queue_processing_scheme) != OPC_NIL)
			(OMS_QSCHEME_VARS_CREATE_FUNC (mother_pool_ptr->queue_processing_scheme)) (OPC_NIL, pool_ptr);
					
		}
	
	FOUT;
	}

ATMC_EXPORT OmsT_Qm_Attributes *
ams_qm_attributes_create (int pool_type, int no_queues, int no_pkts, Boolean create_queue_config)
	{

	OmsT_Qm_Attributes 	*attr_ptr;
	
	/** This functions allocates memory for the attributes of the queue pool **/
	/** These static attributes are common to all the queues which are part  **/
	/** of this pool. The other static parameters which are specific to a    **/
	/** queue are stored in an array, queue_configuration which is part of   **/
	/** this data structure, attributes.                                     **/

	FIN (ams_qm_attributes_create (name, no_queues, no_pkts));
	
	/* Allocate memory to store attribute values */
	attr_ptr = oms_qm_support_attributes_mem_alloc ();

	/* Initialize all member attributes */
	attr_ptr->pool_type = pool_type;
	
	/* the no_queues attribute can also represent the number of subpools if */
	/* the pool contains sub-pools rather than queues                       */
	attr_ptr->no_queues = no_queues;
	attr_ptr->max_total_no_buf_pkts = no_pkts;
	attr_ptr->default_queue = 0;

	/* the specific queue attribute structure is creates only when the pool */
	/* contains queues and not subpools.                                    */
	if (create_queue_config)
		{
		/* Allocate memory for the specific queue attributes */	
		attr_ptr->queue_configuration = (void **) ams_qm_queue_config_mem_alloc (no_queues);
		}
	
	/* Note: the Classification_list field within the attributes is NOT used by ATM */
	
	FRET (attr_ptr);
	}


ATMC_EXPORT int*
ams_qm_prio_array_create (int num_queues, OmsT_Qm_Queue_Pool* pool_ptr)
	{
	int*			temp_prio_ptr = OPC_NIL;
	int				queue_index;
	double          return_value_dbl;
	
	/** Creates an array of the priorities (which	**/
	/** is the queue weight of the queue) for each	**/
	/** queue including the signaling queue			**/
	FIN (ams_qm_prio_array_create (<args>));
	
	temp_prio_ptr = (int*) op_prg_mem_alloc (num_queues * sizeof (int));
	
	for (queue_index = 0; queue_index < num_queues; queue_index++)
		{
		/* Queue with the highest weight will	*/
		/* have the highest priority			*/
		ams_qm_attr_get (pool_ptr, OmsC_Qm_Weight, queue_index, &return_value_dbl);
		temp_prio_ptr [queue_index] = (int) return_value_dbl; 
		}
	
	FRET (temp_prio_ptr);
	}


ATMC_EXPORT int*
ams_qm_pq_priority_mapping_obtain (int* priority_label, int num_queues, Boolean llq_exists)
	{
	int			i, j, q_index, max = -1;
    int*		priority_mapping;
	int			queue_index = 2;
	
	/**  This function creates and returns an integer array that maps      	 **/
	/**  priorities to queue id's. The mapping is obtained by inverting the  **/
	/**  queue id to priority mapping stored in the priority_label array.    **/
	/**  The value of priority_mapping stored in the kth index gives the     **/
	/**  queue with the k-th highest priority.                               **/
	FIN (ams_qm_pq_priority_mapping_obtain (<args>));
	
	/* Allocate memory for the priority_mapping array. */
	priority_mapping = (int *) op_prg_mem_alloc (num_queues * sizeof (int));
	
	/* The signaling queue which is queue index 0	*/
	/* should always have the highest priority		*/
	priority_mapping [num_queues - 1] = AMSC_SIGNALLING_QUEUE;
	
	/* The next highest priority is always the LLQ	*/
	/* if an LLQ has been configured. LLQ's weight	*/
	/* is already a negative value so it does not	*/
	/* have to be reset here.						*/
	if (llq_exists)
		{
		/* LLQ will always be mapped to queue index 1	*/
		priority_mapping [num_queues - 2] = 1;
		queue_index += 1;
		}
	
	/* Loop through the priority_mapping index from high priority to low priority. */
	for (i = (num_queues - queue_index); i > -1; i--) 
		{	
		/* Loop through the queues to find the queue with the highest priority.   */
    	/* Store its priority value in max and its queue_id in queue_index.       */    
		for (j = 1; j < num_queues; j++)
			{
			if (priority_label[j] >= max)
				{
				max = priority_label[j];
				q_index = j;
				}
			}
		/* Store the q_index of the queue with next highest priority.  */
   		priority_mapping [i] = q_index ;
	
		/* Change the priority_label of this queue to a negative value so that it   */
		/* is not picked again in the next iteration as the highest priority queue. */
		priority_label [q_index] = -1;
		
		/* Reset the max value so that it can be used in the next iteration. */
		max = -1;
		}	
	
	FRET (priority_mapping);
	}



ATMC_EXPORT AtmT_Queue_Configuration**
ams_qm_queue_config_mem_alloc (int num_queues)
	{
	AtmT_Queue_Configuration* 	        queue_config_ptr = OPC_NIL;
	AtmT_Queue_Configuration**	        queue_config_pptr = OPC_NIL;
	int									q_index = 0;
	static Pmohandle					queue_config_pmh = OPC_PMO_INVALID;

	/** Function to allocate memory for queue configuration.**/
	/** This data structure stores user configured values.	**/
	FIN (ams_qm_queue_config_mem_alloc (num_queues));

	/* Define pool mem for Queue Configuration */
	if (queue_config_pmh == OPC_PMO_INVALID)
		{
		queue_config_pmh = op_prg_pmo_define ( "ATM Queue Configuration", sizeof (AtmT_Queue_Configuration), 20);
		
		if (queue_config_pmh == OPC_PMO_INVALID)
			op_sim_end ("ATM QoS Support :", "Unable to define pool memory for queue configuration", "", "");
		}
	
	
	/* Allocate memory for queue config place holder */
	queue_config_pptr = (AtmT_Queue_Configuration**)
		op_prg_mem_alloc (num_queues * sizeof (AtmT_Queue_Configuration*));

	if (queue_config_pptr == OPC_NIL)
		op_sim_end ("ATM QoS Support :", "Unable to allocate memory for queue configuration ", "", "");

	/* Allocate queue config memory for each queue */
	for (q_index = 0; q_index < num_queues; q_index++)
		{
		queue_config_ptr = (AtmT_Queue_Configuration*) op_prg_pmo_alloc (queue_config_pmh);
			
		if (queue_config_ptr == OPC_NIL)
			op_sim_end ("ATM QoS Support :", "Unable to allocate memory for queue configuration", "", "");
		
		/* Initialize the members */
		queue_config_ptr->clp0ppd_thres = 0;
		queue_config_ptr->clp1ppd_thres = 0;
		queue_config_ptr->clp0epd_thres = 0;
		queue_config_ptr->clp1epd_thres = 0;
		queue_config_ptr->max_alloc_bw = 0.0;
		queue_config_ptr->max_bufsize = 0;
		queue_config_ptr->the_class = 0;
		queue_config_ptr->efci_thres = 0;
		queue_config_ptr->epd_thres = 0;
		queue_config_ptr->per_vc_flag = OPC_FALSE;
		queue_config_ptr->vc_id_ptr = OPC_NIL;
		queue_config_ptr->queue_label = 0;

		/* Store the queue config in its place holder */
		queue_config_pptr [q_index] = queue_config_ptr;
		}
	
	FRET (queue_config_pptr);
	}

ATMC_EXPORT AtmT_VC_ID**
ams_qm_vc_id_array_update (AtmT_VC_ID** vc_id_arr_ptr, int port, int vpi, 
	int vci, int num_queues)
	{
	AtmT_VC_ID**            new_array = OPC_NIL;
	static Pmohandle		vc_id_pmh = OPC_PMO_INVALID;
	
	/** Function to allocate memory for queue configuration.**/
	/** This data structure stores user configured values.	**/
	FIN (ams_qm_vc_id_array_update (port, vpi, vci, q_index));
	
	/* Define pool mem for Queue Configuration */
	if (vc_id_pmh == OPC_PMO_INVALID)
		{
		vc_id_pmh = op_prg_pmo_define ("ATM VC ID", sizeof (AtmT_VC_ID), 20);
		
		if (vc_id_pmh == OPC_PMO_INVALID)
			op_sim_end ("ATM QoS Support :", "Unable to define pool memory for VC ID", "", "");
		}
	
	
	/* Allocate new memory for VC ID place holder */
	new_array = (AtmT_VC_ID**) op_prg_mem_alloc ((num_queues + 1) * sizeof (AtmT_VC_ID*));
	
	if (new_array == OPC_NIL)
		op_sim_end ("ATM QoS Support :", "Unable to allocate memory for VC ID place holder", "", "");
	
	/* Copy over the original data from the vc_id_arr_ptr */
	if (num_queues > 0)
		{
		op_prg_mem_copy (vc_id_arr_ptr, new_array, (num_queues * sizeof (AtmT_VC_ID*)));
		
		/* Free the previous memory  */
		op_prg_mem_free (vc_id_arr_ptr);
		}
	
	/* Allocate memory for the new vc_id pointer */
	new_array [num_queues] = (AtmT_VC_ID *) op_prg_pmo_alloc (vc_id_pmh);
	
	/* Set the fields in the new pointer   */
	new_array [num_queues]->port = port;
	new_array [num_queues]->vpi = vpi;
	new_array [num_queues]->vci = vci;
	
    /* Set the original pointer to the new place */
	vc_id_arr_ptr = new_array;
	
	
	FRET (vc_id_arr_ptr);
	}

ATMC_EXPORT void
ams_qm_queue_add (OmsT_Qm_Info *qm_info_ptr, OmsT_Qm_Queue_Pool *pool_ptr)
	{
	
	int q_index = 0;
	OmsT_Qm_Queue_Info *qinfo_ptr = OPC_NIL;
	
	/** This function creates the queus for a given pool and initializes them **/
	FIN (ams_qm_queue_add (OmsT_Qm_Info *qm_info_ptr, OmsT_Qm_Queue_Pool *pool_ptr));

	/* Add the queue */
	oms_qm_support_queue_add (qm_info_ptr, pool_ptr, ams_qm_get_cell_count);

	/* Get the index of the queue   */
	q_index = pool_ptr->attributes_ptr->no_queues - 1;
	
	/* Get the pointer to the queue */
	qinfo_ptr = pool_ptr->queue_info_parray[q_index];
	
	/* Initialize the Q scheme variables for this queue */
	if (OMS_QSCHEME_VARS_INIT_FUNC (pool_ptr->queue_processing_scheme) != OPC_NIL)
		(OMS_QSCHEME_VARS_INIT_FUNC (pool_ptr->queue_processing_scheme)) (qinfo_ptr, OPC_NIL);
	
	FOUT;
	}


ATMC_EXPORT int
ams_qm_get_cur_bufsize (OmsT_Qm_Queue_Info *qinfo_ptr)
	{
	int cells;
	
	/** Returns the number of packets in this buffer **/
	FIN (ams_qm_get_cur_bufsize (OmsT_Qm_Queue_Info *qinfo_ptr));

	cells = (int) oms_buffer_num_packets_get (qinfo_ptr->buffer_handle);
	
	FRET (cells);
	}

ATMC_EXPORT void
ams_qm_functions_register (void)
	{
	static Boolean functions_registered = OPC_FALSE;
	
	/* Register the IP output interface specific functions in a	*/
	/* global table. This needs to be done only once.			*/
	FIN (ams_qm_support_functions_register (void));
	
	if (!functions_registered)
		{
		functions_registered = OPC_TRUE;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Attribute_Get_Func] =
			(OmsT_Qm_Arch_Void_Func ) ams_qm_attr_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Drop_Policy_Vars_Create_Func] =
			(OmsT_Qm_Arch_Void_Func ) OPC_NIL;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Drop_Policy_Vars_Update_Func] =
			(OmsT_Qm_Arch_Void_Func ) OPC_NIL;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Drop_Policy_Vars_Delete_Func] =
			(OmsT_Qm_Arch_Void_Func ) OPC_NIL;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Drop_Policy_Vars_Delete_Func] =
			(OmsT_Qm_Arch_Void_Func ) OPC_NIL;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Dequeue_Time_Get_Func] =
			(OmsT_Qm_Arch_Void_Func) ams_qm_dequeue_time_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Service_Time_Get_Func] =
			(OmsT_Qm_Arch_Void_Func) ams_qm_service_time_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Get_Pool_Weight_Func] =
			(OmsT_Qm_Arch_Void_Func) ams_qm_get_pool_weight;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Micro_Sim_Enable_Func] =
			(OmsT_Qm_Arch_Void_Func) ams_qm_micro_sim_enabler;
		}
	
	FOUT;
	}

ATMC_EXPORT void
ams_qm_attr_get (OmsT_Qm_Queue_Pool *pool_ptr, int attr_type, int q_index, double *return_value_dbl)
	{
	
	AtmT_Queue_Configuration *queue_config_ptr = OPC_NIL;
	
	/** This function returns a double value of the specified type of **/
	/** attribute as demanded by the function                         **/
	/** This is a call back function from the oms qm package          **/
	FIN (ams_qm_attr_get (OmsT_Qm_Queue_Pool *pool_ptr, int attr_type, int q_index, double *return_value_dbl));
	
	if (pool_ptr->attributes_ptr->pool_type != AtmT_Per_VC_Pool)
		queue_config_ptr = (AtmT_Queue_Configuration *) pool_ptr->attributes_ptr->queue_configuration [q_index];
	else
		queue_config_ptr = (AtmT_Queue_Configuration *) pool_ptr->attributes_ptr->queue_configuration [0];
	
	switch (attr_type)
		{
		case OmsC_Qm_Weight:
			*return_value_dbl = (double) queue_config_ptr->queue_weight;
		
			/* Make sure to set the weight of the signaling queue to 1 	*/
			/* that we always service this queue. The counter for the 	*/
			/* signaling queue will not be decremented					*/
			if (queue_config_ptr->queue_label == AMSC_SIGNALLING_QUEUE)
				(*return_value_dbl) = 1.0;
		  
			break;

		case OmsC_Qm_Max_Size:
			*return_value_dbl = queue_config_ptr->max_bufsize;
			break;
		
		case OmsC_Qm_Queue_Type:
			if (queue_config_ptr->queue_label == AMSC_SIGNALLING_QUEUE)
				*return_value_dbl = (double) OMSC_NON_DATA_QUEUE;
			else
				*return_value_dbl = (double) OMSC_DEFAULT_QUEUE;
			break;
			
		case OmsC_Qm_Pool_Type:
			*return_value_dbl = (double) pool_ptr->attributes_ptr->pool_type;
			break;

	    case OmsC_Qm_LLQ_Rate_Limit:
			*return_value_dbl = OMS_LLQ_RATE_LIMITER_NOT_USED;
			break;

		default:
			*return_value_dbl = 1.0;
			break;
		}
	
	FOUT;
	
	}


ATMC_EXPORT void
ams_qm_pktinfo_print (Packet* PRG_ARG_UNUSED (pkptr), OmsT_Qm_Pkt_Info qm_pkt_info)
	{
	char	disp_string1 [255], disp_string2 [255], disp_string3 [255];
	AtmT_Pkt_Info	this_pkt_info;

	/** Prints the infomation for the packet **/
	FIN (ams_qm_pktinfo_print (OmsT_Qm_Pkt_Info pkt_info));
	
	if (!op_prg_odb_ltrace_active ("atm_qos"))
		FOUT;
	
	this_pkt_info = qm_pkt_info.atm_pkt_info;
	
	sprintf (disp_string1, "Queue index of the new packet: %d", this_pkt_info.queue_id); 
	
	sprintf (disp_string2, "Index of the VC of the new packet: %d", this_pkt_info.vci);
	
	sprintf (disp_string3, "For the new packet: SOP: %d\tCOP: %d\tEOP: %d", this_pkt_info.sop,
		this_pkt_info.cop, this_pkt_info.eop);
	
	op_prg_odb_print_major ("** Information about the Incoming ATM Packet **",
		disp_string1, disp_string2, disp_string3, OPC_NIL);

	FOUT;
	}

ATMC_EXPORT int
ams_qm_get_cell_count (void* element)
	{
	int pkt_size;
	int cell_count;
	Packet* pkptr = OPC_NIL;
	
	/** Determine the cell count for the given packet **/
	FIN (ams_qm_get_cell_count (Packet* pkptr));

	/* Cast the element into the packet                */
	pkptr = (Packet *) element;
	
	/* For frames, compound cell, compute number of cells    */
	pkt_size = (int) op_pk_total_size_get (pkptr);
	
	/* Find the number of constituent ATM 	*/
	/* cells in one incoming packet.		*/
	cell_count = pkt_size / AMSC_ATM_CELL_SIZE;	
	
	/* If the packet is not a multiple of one ATM cell size	*/
	/* add an extra cell to compensate for the fraction.	*/
	if ((pkt_size != AMSC_ATM_CELL_SIZE) &&
		(pkt_size % AMSC_ATM_CELL_SIZE) != 0)
		cell_count += 1;
		
	FRET (cell_count);	
	}


ATMC_EXPORT double
ams_qm_dequeue_time_get (OmsT_Qm_Info* qm_info, double curr_time, 
	double prev_dep_time)
	{
	int 	  delta_num_slots;
    double    deq_time = 0.0;
	double	  cur_deq_minus_prev_deq = 0.0;	
	double    cell_tx_time = 2.7e-8;
	
    /** This function determines the time to dequeue from the last  **/
	/** dequeue.                                                    **/
    FIN (ams_qm_dequeue_time_get (tx_delay, curr_time, last_deq_t, slot_offset));

	/* Calculate the transmission time of one cell. */
	if (qm_info->service_rate > 0)
		cell_tx_time = (double) AMSC_ATM_CELL_SIZE / qm_info->service_rate;
		
	delta_num_slots = ams_qm_delta_slots_get (cell_tx_time, curr_time, prev_dep_time);
	
	while (delta_num_slots == ATMC_MAX_INT_VALUE)
		{
		/* It has been a long time since a packet has	*/
		/* been dequeued from this port. Keep advancing	*/
		/* previous_departure_time by MAX_INT until we	*/
		/* get valid number of slots.					*/
		prev_dep_time = (ATMC_MAX_INT_VALUE * cell_tx_time) + prev_dep_time;
		
		delta_num_slots = ams_qm_delta_slots_get (cell_tx_time, curr_time, prev_dep_time);
		}
		
	cur_deq_minus_prev_deq = (delta_num_slots + 1 /*slot_offset*/) * cell_tx_time;
	
	deq_time = cur_deq_minus_prev_deq + prev_dep_time;
	
	FRET (deq_time);	
	}

ATMC_EXPORT int
ams_qm_delta_slots_get (double tx_delay, double curr_time, double prev_dep_time)
	{
    double    delta_num_slots_as_double = 0.0;
    int       delta_num_slots = 0;

	/* Get the difference in slots */
	FIN (ams_qm_delta_slots_get (tx_delay, curr_time, prev_dep_time));

    /* Compute the number of slots from previous pkt dequeue	*/
	/* One ATM Cell tx_delay is maintained in the servie_rate 	*/
    delta_num_slots_as_double = (curr_time - prev_dep_time) / tx_delay;

    /* The Number of Slots can exceed the maximum allowed double value */
    /* if the cell_tx_delay is very small.                             */
    if (delta_num_slots_as_double > ATMC_DBL_MAX_INT_VALUE)
        delta_num_slots = ATMC_MAX_INT_VALUE;
    else
        delta_num_slots = (int) delta_num_slots_as_double;
	
	FRET (delta_num_slots);
	}	
	
	
ATMC_EXPORT double
ams_qm_service_time_get (OmsT_Qm_Info* qm_info, Packet* pkptr)
	{
	double    service_time = 0.0;
	double    cell_tx_time = 2.7e-8;
	int       cell_count = 0;

	/** This function determines the delta service time for **/
	/** the given packet.                                   **/
	FIN (ams_qm_service_time_get (pkptr, tx_delay));
	
    /* For frames, compound cell, compute number of cells    */
	cell_count = ams_qm_get_cell_count (pkptr);
	
	/* Calculate the transmission time of one cell. */
	if (qm_info->service_rate > 0)
		cell_tx_time = (double) AMSC_ATM_CELL_SIZE / qm_info->service_rate;
	
	if (cell_count == 1)
		service_time = cell_tx_time;
	else		
		service_time = (double) cell_count * cell_tx_time;
	
	FRET (service_time);
	}

ATMC_EXPORT int
ams_qm_get_pool_weight (OmsT_Qm_Queue_Pool* pool_ptr)
	{
	int 	weight_int 			= 0;
	int		p_index    			= 0;
	int		q_index				= 0;
	double  attrib_value_dbl 	= 0.0;
	
	/** This function goes over all the sub pools and their **/
	/** queues and add up the weights of all the queues and **/
	/** return it back                                      **/
	FIN (ams_qm_get_pool_weight (OmsT_Qm_Queue_Pool* pool_ptr));
	
	if (pool_ptr != OPC_NIL)
		{
		if (pool_ptr->queue_pool_parray != OPC_NIL)
			{
			for (p_index = 0; p_index < pool_ptr->attributes_ptr->no_queues; p_index++)
				{
				weight_int += ams_qm_get_pool_weight (pool_ptr->queue_pool_parray [p_index]);
				}
			}
		else
			{
			for (q_index = 0; q_index < pool_ptr->attributes_ptr->no_queues; q_index++)
				{
				/* Get the weight of the queue.	                */
				ams_qm_attr_get (pool_ptr, OmsC_Qm_Weight, q_index, &attrib_value_dbl);
				
				if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
					weight_int = (int) attrib_value_dbl;
				else	
					weight_int += (int) attrib_value_dbl;
				}
			}
		}
	
	FRET (weight_int);
	
	}

ATMC_EXPORT Boolean
ams_qm_micro_sim_enabler (OmsT_Qm_Queue_Info*	qinfo_ptr)
	{
	OmsT_Qm_Queue_Pool*			pool_ptr = OPC_NIL;
	AtmT_Queue_Configuration*	queue_config_ptr = OPC_NIL;
	
	/** Procedure to check if micro-sim needs	**/
	/** to be enabled in a given queue.			**/
	/** This function is a call-back from oms_	**/
	/** micro_sim package.						**/
	FIN (ams_qm_micro_sim_enabler (OmsT_Qm_Queue_Info*	qinfo_ptr));

	pool_ptr = qinfo_ptr->parent_queue_pool_ptr;
	
	/* Cache the queue configuration pointer    */
	if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
		{
		/* This is a Per VC sub pool            */ 
		queue_config_ptr = (AtmT_Queue_Configuration*)
			pool_ptr->attributes_ptr->queue_configuration[0];
		}
	else
		{
		/* This is not a per VC sub pools       */ 
		queue_config_ptr = (AtmT_Queue_Configuration*)
			pool_ptr->attributes_ptr->queue_configuration[qinfo_ptr->queue_index];
		}

	/* Cell is enqueued in a per-VC ABR queue */
	if (queue_config_ptr->the_class == AMSC_QOS_CLASS_ABR)
		{
		/* This is a ABR queue, do not enable micro-sim */		
		FRET (OPC_FALSE);
		}
	else
		{
		FRET (OPC_TRUE);
		}
	}
