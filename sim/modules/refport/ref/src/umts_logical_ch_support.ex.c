/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/umts/umts_logical_ch_support.ex.c (38091 bytes, 1080 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in for umts_gtp (sim/umts-gtp), as bulk_import.tsv names it in that model's closure.
 */
/* umts_logical_ch_support.ex.c */
/* Global variables and functions to support multiplexing	*/
/* logical channels over transport channels in UE and RNC.	*/

/****************************************/
/*      Copyright (c) 1987-2008       	*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include "umts_defs.h"
#include "umts_logical_ch_support.h"
#include "oms_qm.h"
#include "oms_buffer.h"
#include "oms_buffer_pk.h"
#include "ip_qos_support.h"


/** Global variables and their initializations.		**/

/* Declare a global count of logical channels in network.		*/
/* Used to give each logical channel a globally unique index.	*/
int								global_logical_ch_count			= 0;

/* Declare a global count of logical signaling channels in		*/
/* network. Used to give each logical signaling channel a 		*/
/* globally unique index.										*/
int								global_logical_sig_ch_count		= 0;

/* Declare a global array of logical channel configurations		*/
/* indexed by UE index.											*/
UmtsT_Logical_Chs_on_UE*		global_logical_chs_by_ue 		= OPC_NIL;

/* Declare a global array of logical signaling channel 			*/
/* configurations	indexed by UE index.						*/
UmtsT_Logical_Chs_on_UE *		global_logical_sig_chs_by_ue 		= OPC_NIL;

/* Declare a global array of logical channel configurations		*/
/* mapped by ToS and indexed by UE index.						*/
UmtsT_Logical_Ch_Tos_Mapping*	global_logical_ch_tos_by_ue 	= OPC_NIL;

/* Declare a global array of logical signaling channel mappings */
/* indexed by UE index.											*/
PrgT_String_Hash_Table **		global_logical_sig_ch_mappings	= OPC_NIL;

/** Function Definitions							**/

/** FUNCTIONS USED BY GMM							**/

void
umts_logical_ch_info_init (int num_ues)
	{
	int ue;
	
	/** Allocate memory for global logical channel info structs	**/
	/** and initialize entry for each UE in the network.		**/
	FIN (umts_logical_ch_info_init (num_ues));

	/* Initialize array of logical channel info per UE.			*/
	if (global_logical_chs_by_ue == OPC_NIL)
		{
		/* Allocate array indexed by UE index.					*/
		global_logical_chs_by_ue = (UmtsT_Logical_Chs_on_UE*)
			op_prg_mem_alloc (num_ues * sizeof (UmtsT_Logical_Chs_on_UE));
		
		/* Initialize each UE's entry.							*/
		for (ue = 0; ue < num_ues; ue++)
			{
			global_logical_chs_by_ue[ue].ue_index 				= ue;
			global_logical_chs_by_ue[ue].num_logical_chs 		= 0;
			global_logical_chs_by_ue[ue].logical_ch_info_array 	= OPC_NIL;
			}
		}

	/* Initialize array of ToS to Logical Channel mappings per UE.*/
	if (global_logical_ch_tos_by_ue == OPC_NIL)
		{
		/* Allocate array indexed by UE index.					*/
		global_logical_ch_tos_by_ue = (UmtsT_Logical_Ch_Tos_Mapping*)
			op_prg_mem_alloc (num_ues * sizeof (UmtsT_Logical_Ch_Tos_Mapping));
		
		/* Initialize each UE's entry.							*/
		for (ue = 0; ue < num_ues; ue++)
			{
			global_logical_ch_tos_by_ue[ue].ue_index				= ue;
			global_logical_ch_tos_by_ue[ue].tos_type				= UmtsC_Tos_Undefined;
			global_logical_ch_tos_by_ue[ue].logical_ch_info_by_tos	= OPC_NIL;
			}
		}

	FOUT;
	}
	
void
umts_logical_ch_info_entry_init (int ue_index, UmtsT_Tos_Type tos_type, int num_logical_chs)
	{
	int	num_tos_entries;
	int	entry;
	
	/** Allocate memory for this UE's logical channel information.**/
	FIN (umts_logical_ch_info_entry_init (ue_index, tos_type, num_logical_chs));

	/* Allocate UE's array of logical link info indexed by logical link.*/
	if (global_logical_chs_by_ue != OPC_NIL &&
		global_logical_chs_by_ue[ue_index].logical_ch_info_array == OPC_NIL)
		{
		global_logical_chs_by_ue[ue_index].num_logical_chs = num_logical_chs;
		global_logical_chs_by_ue[ue_index].logical_ch_info_array = (UmtsT_Logical_Ch_Info**)
			op_prg_mem_alloc (num_logical_chs * sizeof (UmtsT_Logical_Ch_Info*));

		/* Initialize all logical channel info struct ptrs to NULL.*/
		/* UEs will fill this with ptrs to their logical ch info.  */
		for (entry = 0; entry < num_logical_chs; entry++)
			{
			global_logical_chs_by_ue[ue_index].logical_ch_info_array[entry] = OPC_NIL;
			}
		}
	
	/* Allocate UE's array of logical link info indexed by ToS/Diffserv.*/
	if (global_logical_ch_tos_by_ue != OPC_NIL &&
		global_logical_ch_tos_by_ue[ue_index].logical_ch_info_by_tos == OPC_NIL &&
		tos_type != UmtsC_Tos_Undefined)
		{
		if (tos_type == UmtsC_Tos_Tos)
			num_tos_entries = UMTSC_NUM_TOS_CLASSES;
		else /* tos_type == UmtsC_Tos_Diffserv */
			num_tos_entries = UMTSC_NUM_DIFFSERV_CLASSES;
		
		global_logical_ch_tos_by_ue[ue_index].tos_type 					= tos_type;
		global_logical_ch_tos_by_ue[ue_index].logical_ch_info_by_tos 	= (UmtsT_Logical_Ch_Info**)
			op_prg_mem_alloc (num_tos_entries * sizeof (UmtsT_Logical_Ch_Info*));

		/* Initialize all logical channel info struct ptrs to NULL.*/
		/* UEs will fill this with ptrs to their logical ch info.  */
		for (entry = 0; entry < num_tos_entries; entry++)
			{
			global_logical_ch_tos_by_ue[ue_index].logical_ch_info_by_tos[entry] = OPC_NIL;
			}
		}
	
	FOUT;
	}

int
umts_logical_ch_qos_get (int ue_index, int ip_tos, UmtsT_Logical_Ch_Info** logical_ch_info_ptr_ptr)
	{
	UmtsT_Logical_Ch_Info*	logical_ch_info_ptr	= OPC_NIL;
	int						qos 				= -2;
	int						tos_value;
	
	char					str1 [256];

	FIN (umts_logical_ch_qos_get (ue_index, ip_tos, logical_ch_info_ptr_ptr));
	
	/* Determine which logical channel to use; then determine which		*/
	/* transport channel (QoS) this logical channel maps to.			*/
	if (global_logical_ch_tos_by_ue[ue_index].tos_type == UmtsC_Tos_Tos)
		{
		tos_value = IP_PREC_COMPONENT (ip_tos);
		}
	else /* using Diffserv*/
		{
		tos_value = UMTS_DIFFSERV_COMPONENT (ip_tos);
		}
	logical_ch_info_ptr = global_logical_ch_tos_by_ue[ue_index].logical_ch_info_by_tos[tos_value];
	
	/* If this ToS/DiffServ does not map to any logical channel, map it	*/
	/* to the first logical channel defined on this UE and notify user.	*/
	if (logical_ch_info_ptr == OPC_NIL)
		{
		/* Grab the first logical channel on this UE (index = 0).		*/
		logical_ch_info_ptr = global_logical_chs_by_ue[ue_index].logical_ch_info_array[0];

		/* Add this ToS/DiffServ to this logical channel.				*/
		logical_ch_info_ptr->supported_tos_diffserv_array[logical_ch_info_ptr->num_supported_tos_diffserv++] = tos_value;
		
		/* Add this logical channel to global ToS mapping.				*/
		global_logical_ch_tos_by_ue[ue_index].logical_ch_info_by_tos[tos_value] = logical_ch_info_ptr;
		
		/* Write log message.											*/
		if (global_logical_ch_tos_by_ue[ue_index].tos_type == UmtsC_Tos_Tos)
			{
			sprintf (str1, "ToS (%d)", tos_value);
			}
		else /* using Diffserv*/
			{
			sprintf (str1, "DiffServ (%d)", tos_value * 4);
			}
		op_prg_log_entry_write (logical_ch_info_ptr->logical_ch_config_log_handle,
			"ERROR(S):\n"
			" %s is not mapped to any logical channel on this UE.\n" 
			"\n"
			"SUGGESTION(S):\n"
			" Make sure that each ToS/DiffServ in use is mapped to\n"
			" one logical channel.\n"
			"\n"
			"REMEDIAL ACTION(S):\n"
			" %s mapped to first logical channel on this UE (%s).\n",
			str1, str1, logical_ch_info_ptr->name);
		}

	/* Read QoS value to return.										*/
	if (logical_ch_info_ptr != OPC_NIL)
		{
		qos = logical_ch_info_ptr->qos;
		}
		
	/* Fill passed logical channel info ptr.							*/
	if (logical_ch_info_ptr_ptr != OPC_NIL)
		{
		*logical_ch_info_ptr_ptr = logical_ch_info_ptr;
		}
	
	FRET (qos);
	}

void
umts_logical_sig_ch_info_init (int num_ues)
	{
	int ue;
	
	/** Allocate memory for global logical signaling channel	**/
	/** info structs and initialize entry for each UE in the 	**/
	/** network.												**/
	FIN (umts_logical_sig_ch_info_init (num_ues));

	/* Initialize array of logical signaling channel info 		*/
	/* per UE.													*/
	if (global_logical_sig_chs_by_ue == OPC_NIL)
		{
		/* Allocate array indexed by UE index.					*/
		global_logical_sig_chs_by_ue = (UmtsT_Logical_Chs_on_UE*)
			op_prg_mem_alloc (num_ues * sizeof (UmtsT_Logical_Chs_on_UE));
		}
		
	if (global_logical_sig_ch_mappings == OPC_NIL)
		{
		/* Allocate array indexed by UE index.					*/
		/* Each individual element will be intialized later.	*/
		global_logical_sig_ch_mappings = (PrgT_String_Hash_Table **)
			op_prg_mem_alloc (num_ues * sizeof (PrgT_String_Hash_Table *));
		}

	if (global_logical_sig_chs_by_ue != OPC_NIL ||
		global_logical_sig_ch_mappings != OPC_NIL)
		{
		/* Initialize each UE's entry.								*/
		for (ue = 0; ue < num_ues; ue++)
			{
			if (global_logical_sig_chs_by_ue != OPC_NIL)
				{
				global_logical_sig_chs_by_ue [ue].ue_index 				= ue;
				global_logical_sig_chs_by_ue [ue].num_logical_chs 		= 0;
				global_logical_sig_chs_by_ue [ue].logical_ch_info_array 	= OPC_NIL;
				}
			if (global_logical_sig_ch_mappings != OPC_NIL)
			    {
			    global_logical_sig_ch_mappings [ue] = OPC_NIL;
				}
			}
		}

	FOUT;
	}

void
umts_logical_sig_ch_info_entry_init (int ue_index, int num_logical_chs)
	{
	int	entry;
	
	/** Allocate memory for this UE's logical signaling channel	**/
	/** information.											**/
	FIN (umts_logical_sig_ch_info_entry_init (ue_index, num_logical_chs));

	/* Allocate UE's array of logical signaling channel info 	*/
	/* indexed by logical signaling channel.					*/
	if (global_logical_sig_chs_by_ue != OPC_NIL &&
		global_logical_sig_chs_by_ue [ue_index].logical_ch_info_array == OPC_NIL)
		{
		global_logical_sig_chs_by_ue [ue_index].num_logical_chs = num_logical_chs;
		global_logical_sig_chs_by_ue [ue_index].logical_ch_info_array = (UmtsT_Logical_Ch_Info**)
					op_prg_mem_alloc (num_logical_chs * sizeof (UmtsT_Logical_Ch_Info *));

		/* Initialize all logical signaling channel info struct */
		/* ptrs to NULL. UEs will fill this with ptrs to their 	*/
		/* logical ch info.  									*/
		for (entry = 0; entry < num_logical_chs; entry++)
			{
			global_logical_sig_chs_by_ue [ue_index].logical_ch_info_array[entry] = OPC_NIL;
			}
		}
		
	FOUT;
	}

/** FUNCTIONS USED BY RLC/MAC									**/

OmsT_Qm_Info*
umts_logical_ch_qm_info_create (int qos, int num_queues, UmtsT_Logical_Ch_Info** queue_config_array, int queue_scheme, Log_Handle log_handle, Boolean write_log)
	{
	OmsT_Qm_Info*		qm_info_ptr		= OPC_NIL;
	
	char				str1 [256];
	OmsT_Buffer_Create	status;
	OmsT_Qm_Queue_Pool*	root_pool_ptr 	= OPC_NIL;
	int 				qm_intf_index;

	/** Creates and initializes the queue manager struct used	**/
	/** to queue packets in logical channels for a given QoS.	**/
	FIN (umts_logical_ch_qm_info_create (qos, num_queues, queue_config_array, queue_scheme, log_handle, write_log));
	
	/* Register callback functions used by OMS_QM.			*/
	umts_logical_ch_qm_functions_register ();
	
	/* Create the queue manager info struct.				*/
	if (qos == UMTSC_QOS_SIGNALING)
		qm_intf_index = UMTSC_QOS_SIG_INDEX;
	else
		qm_intf_index = qos;
	qm_info_ptr = Oms_Qm_Info_Create (qm_intf_index, 0.0, umts_logical_ch_qm_info_assign, OPC_NIL,
										OmsC_Qm_Priority_Queuing, op_pro_self (), OmsC_Qm_UMTS, OPC_NIL);
	
	/* Assume infinite memory size for the queues.  Packets	*/
	/* will be dropped if they stay in the queue too long.	*/
	qm_info_ptr->max_buffer_size = OmsC_Buffer_Infinite;
	
	/* Create the shared buffer space to be used by the		*/
	/* queues of the transport channel.						*/
	if (qos == UMTSC_QOS_SIGNALING)
		sprintf (str1, "SIG");
	else
		sprintf (str1, "QoS%d", qos);
	qm_info_ptr->buffer_pool_handle = oms_buffer_pk_pool_create (OmsC_Buffer_Infinite, OmsC_Buffer_Infinite, OPC_NIL, OPC_NIL,
																str1, qm_info_ptr, &status);
	
	/* Make sure that the pool was created.					*/
	if (status != OmsC_Buffer_Create_Success)
		op_sim_end ("Could not allocate buffer pool memory for the transport channel.", "", "", "");
	
	/* Create the root queue pool for the transport channel.*/
	root_pool_ptr = qm_info_ptr->child_queue_pool_ptr = umts_logical_ch_qm_queue_pool_create (qm_info_ptr);
	
	/* Create the queues directly under the root queue pool.*/
	root_pool_ptr->attributes_ptr = umts_logical_ch_pool_queues_create (num_queues, OmsC_Buffer_Infinite);
	
	/* Queue configuration is an array of logical 			*/
	/* channel info structs indexed by queue index.			*/
	/* Link queue configuration with OMS_QM's queue config.	*/
	root_pool_ptr->attributes_ptr->queue_configuration = (void **) queue_config_array;
	
	/* Create the priority mapping of the queue pool, which	*/
	/* determines the order of the queues based on their	*/
	/* priorities.											*/
	root_pool_ptr->attributes_ptr->priority_mapping = umts_logical_ch_queues_priority_mapping_create (queue_config_array, num_queues, queue_scheme, log_handle, write_log);
	
	/* Set the queue processing scheme.						*/
	switch (queue_scheme)
		{
		case UmtsC_MAC_Scheduling_Strict_Priority: root_pool_ptr->queue_processing_scheme = OmsC_Qm_Priority_Queuing; break;
		case UmtsC_MAC_Scheduling_WRR:             root_pool_ptr->queue_processing_scheme = OmsC_Qm_WRR_Queuing;      break;
		case UmtsC_MAC_Scheduling_MWRR:            root_pool_ptr->queue_processing_scheme = OmsC_Qm_MWRR_Queuing;
		}
	
	/* Finally create the queues under the root queue pool.	*/
	oms_qm_support_queues_create (qm_info_ptr, root_pool_ptr, num_queues, OPC_NIL);
	
	/* Initialize qscheme variables that are queue-local,	*/		
	/* pool-local and pool-wide.							*/
	oms_qm_initialize_all_pools (root_pool_ptr, op_sim_time ());
	
	FRET (qm_info_ptr);
	}

void
umts_logical_ch_qm_functions_register ()
	{
	static Boolean	umts_functions_registered = OPC_FALSE;
	
	/** This function registers UMTS-related OMS-QM call-back	**/
	/** functions in a global table, which needs to be done		**/
	/** only once.												**/
	FIN (umts_logical_ch_qm_functions_register ());

	if (umts_functions_registered == OPC_FALSE)
		{
		umts_functions_registered = OPC_TRUE;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Attribute_Get_Func] =
			(OmsT_Qm_Arch_Void_Func) umts_logical_ch_qm_attr_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Enqueue_Test_Func] =
			(OmsT_Qm_Arch_Void_Func ) umts_logical_ch_qm_enqueue_test;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Dequeue_Test_Func] =
			(OmsT_Qm_Arch_Void_Func ) umts_logical_ch_qm_dequeue_test;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Dequeue_Schedule_Func] =
			(OmsT_Qm_Arch_Void_Func ) OPC_NIL;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Drop_Policy_Vars_Create_Func] =
			(OmsT_Qm_Arch_Void_Func) OPC_NIL;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Drop_Policy_Vars_Update_Func] =
			(OmsT_Qm_Arch_Void_Func) OPC_NIL;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Drop_Policy_Vars_Delete_Func] =
			(OmsT_Qm_Arch_Void_Func) OPC_NIL;
		
		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Dequeue_Time_Get_Func] =
			(OmsT_Qm_Arch_Void_Func) umts_logical_ch_qm_dequeue_time_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Service_Time_Get_Func] =
			(OmsT_Qm_Arch_Void_Func) umts_logical_ch_qm_service_time_get;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Get_Pool_Weight_Func] =
			(OmsT_Qm_Arch_Void_Func) OPC_NIL;

		OmsI_Arch_Specific_Func_Table [OmsC_Qm_UMTS][OmsC_Qm_Micro_Sim_Enable_Func] =
			(OmsT_Qm_Arch_Void_Func) umts_logical_ch_qm_micro_sim_disable;
		}
	
	FOUT;
	}

OmsT_Qm_Info*
umts_logical_ch_qm_info_assign (int PRG_ARG_UNUSED (interface_row_index), double PRG_ARG_UNUSED (speed), 
	OmsT_Qm_Info * qm_info, OmsT_Buffer_Pool_Handle PRG_ARG_UNUSED (buffer_pool_handle))
	{	
	/** This is a dummy function which is being called to  		**/
	/** comply with the generality of the structure. Since all	**/
	/** the used fields are initialized at a later stage, no	**/
	/** initialization is done in this function.				**/ 
	FIN (umts_logical_ch_qm_info_assign (interface_row_index, speed, qm_info, buffer_pool_handle));

	FRET (qm_info);
	}

OmsT_Qm_Queue_Pool*
umts_logical_ch_qm_queue_pool_create (OmsT_Qm_Info* qm_info_ptr)
	{
	OmsT_Qm_Queue_Pool* queue_pool_ptr;

	/** This function create the root (top) queue pool under	**/
	/** the Oms_Qm_Info data structure.							**/
	FIN (umts_logical_ch_qm_queue_pool_create (qm_info_ptr));

	/* Allocate memory for the information record.				*/
	queue_pool_ptr = oms_qm_support_queue_pool_mem_alloc ();

	/* Intialize the fields that won't be initialized by the	*/
	/* calling code.											*/
	queue_pool_ptr->buffer_pool_handle = qm_info_ptr->buffer_pool_handle;
	queue_pool_ptr->qmgmt_info_ptr     = qm_info_ptr;
	queue_pool_ptr->qscheme_vars_ptr   = OPC_NIL;
	queue_pool_ptr->queue_to_service   = OMSC_UNASSIGNED;	
	queue_pool_ptr->queue_counter_sum  = 0.0;
	queue_pool_ptr->queue_weight_sum   = 0.0;
	
	FRET (queue_pool_ptr);
	}

OmsT_Qm_Attributes*
umts_logical_ch_pool_queues_create (int queue_or_pool_count, int buffer_size_pkts)
	{
	OmsT_Qm_Attributes*	pool_attr_ptr;
	
	/** This function initiates the creation the array of the	**/
	/** queues or the queue pools of a queue pool, whose number	**/
	/** is provided.											**/
	FIN (umts_logical_ch_pool_queues_create (queue_or_pool_count, buffer_size_pkts));
	
	/* Allocate memory for the configuration record.			*/
	pool_attr_ptr = oms_qm_support_attributes_mem_alloc ();
	
	/* Set the number of queues or sub-pools.					*/
	pool_attr_ptr->no_queues = queue_or_pool_count;
	
	/* Set the total buffer size of the pool.					*/
	pool_attr_ptr->max_total_no_buf_pkts = buffer_size_pkts;
	
	FRET (pool_attr_ptr);
	}

int*
umts_logical_ch_queues_priority_mapping_create (UmtsT_Logical_Ch_Info** queue_config_array, int num_queues, int queue_scheme, Log_Handle log_handle, Boolean write_log)
	{
	int			i,k;
	int			max_priority, max_prio_queue_index;
	int*		index_to_prio_arr;
	int*		priority_mapping_arr;
	
	/** This function is called for queue pools that follow		**/
	/** strict priority queuing. It creates and returns an		**/
	/** integer array in which the queue indices are sorted 	**/
	/** based on their priorities from lowest to the highest.	**/
	FIN (umts_logical_ch_queues_priority_mapping_create (queue_config_array, num_queues, queue_scheme, log_handle, write_log));
	
	/* Create a temporary table between the queue indices and	*/
	/* priorities to be used to sort the priority values.		*/
	index_to_prio_arr = (int *) op_prg_mem_alloc (num_queues * sizeof (int));
	for (i = 0; i < num_queues; i++)
		index_to_prio_arr [i] = queue_config_array[i]->priority;
	
	/* Create the array that will be used for the mapping.		*/
	priority_mapping_arr = (int *) op_prg_mem_alloc (num_queues * sizeof (int));
	
	/* Find the queue with the highest priority among the		*/
	/* remaining ones and repeat this "queue_count" times.		*/
	for (k = num_queues - 1; k >= 0 ; k--)
		{
		/* Find the queue with the highest priority.			*/
		max_priority = -1;
		for (i = num_queues - 1; i >= 0; i--)
			{
			if (index_to_prio_arr [i] > max_priority)
				{
				max_priority = index_to_prio_arr [i];
				max_prio_queue_index = i;
				}
			
			/* Check for the error condition that two queues 	*/
			/* have the same priority.							*/
			else if (index_to_prio_arr [i] == max_priority)
				{
				/* If queue scheme is Strict Priority and		*/
				/* multiple logical channels have the same		*/
				/* priority, write log message.					*/
				if (write_log == OPC_TRUE && queue_scheme == UmtsC_MAC_Scheduling_Strict_Priority)
					{
					umts_logical_ch_equal_priority_queues_log_write (log_handle, queue_config_array[max_prio_queue_index]->name, queue_config_array[i]->name, max_priority);
					}
				}
			}
	
		/* Mark the highest priority queue as the next one in	*/
		/* the list and reset its priority so that we skip it	*/
		/* in the remaining rounds.								*/
		priority_mapping_arr [k] = max_prio_queue_index;
		index_to_prio_arr [max_prio_queue_index] = -2;
		}
	
	/* Free the temporary array.								*/
	op_prg_mem_free (index_to_prio_arr);
	
	/* Return the priority to index mapping array.				*/
	FRET (priority_mapping_arr);
	}

void
umts_logical_ch_equal_priority_queues_log_write (Log_Handle log_handle, char* max_prio_ch_name, char* other_ch_name, int priority)
	{
	FIN (umts_logical_ch_equal_priority_queues_log_write (log_handle, max_prio_ch_name, other_ch_name, priority));
	
	op_prg_log_entry_write (log_handle,
	    "ERROR(S):\n"
		" Same priority value (%d) is assigned to two logical channels,\n" 
		" channels \"%s\" and \"%s\". \n"
		" Two or more channels having the same priority is not an allowed \n"
		" configuration by \"strict priority\" queuing scheme. All queues \n"
		" must have distinct priority values.\n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Make sure that all logical channels have distinct priority values.\n"
		" 2. Delete one of the two logical channels that have the same priority\n"
		"    and map the user priority values originally mapped to\n"
		"    the deleted channel to the channel that is kept.\n"
		" 3. Use a different queuing scheme that utilizes weights\n"
		"    rather than priority values. Note that different channels\n"
		"    can have the same weight value.\n"
		"\n"
		"REMEDIAL ACTION(S):\n"
		" Logical channel \"%s\" will be assumed to have \n"
		" higher priority than logical channel \"%s\".\n", 
		priority, max_prio_ch_name, other_ch_name, max_prio_ch_name, other_ch_name);

	FOUT;
	}

Packet*
umts_logical_ch_pk_dequeue (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr)
	{
	Packet*	pkptr					= OPC_NIL;
	int		dequeued_queue_index 	= -1;
	double	service_end_time;
	
	/** Wrapper function to dequeue packet from transport		**/
	/** channel's pool of logical channel queues.				**/
	FIN (umts_logical_ch_pk_dequeue (logical_ch_pool_ptr));

	/* Only try to dequeue if there are packets in the queue.	*/
	if (logical_ch_pool_ptr->num_pks_enqueued > 0)
		{
		Oms_Qm_Packet_Dequeue (&(logical_ch_pool_ptr->transport_ch_qm_info_ptr->child_queue_pool_ptr), &dequeued_queue_index, &service_end_time, OPC_NIL);
		pkptr = logical_ch_pool_ptr->transport_ch_qm_info_ptr->sending_packet_ptr;
		}

	/* Decrement the count of enqueued packets.					*/
	if (pkptr != OPC_NIL)
		{
		logical_ch_pool_ptr->num_pks_enqueued--;
		
		if (op_prg_odb_ltrace_active ("umts_log_sig_chnl") || op_prg_odb_ltrace_active ("umts"))
			{
			if (logical_ch_pool_ptr->qos == UMTSC_QOS_SIGNALING)
				{
				char str [256];
				if (pkptr != OPC_NIL)
					sprintf (str, "UE%d dequeued a packet [ID: " OPC_PACKET_ID_FMT "] from logical signaling channel", logical_ch_pool_ptr->ue_index, op_pk_id (pkptr));
				else
					sprintf (str, "UE%d Falied to dequeue a packet from logical signaling channel.", logical_ch_pool_ptr->ue_index);

				op_prg_odb_print_minor (str, OPC_NIL, OPC_NIL);
				}
			}
  		}
	
	FRET (pkptr);
	}

void
umts_logical_ch_pool_flush (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr)
	{
	Packet*	destroy_pkptr	= OPC_NIL;
	Ici*	destroy_iciptr	= OPC_NIL;
	
	FIN (umts_logical_ch_pool_flush (logical_ch_pool_ptr));
	
	/* Make sure there are logical channel queues for this pool	*/
	/* before trying to flush them.								*/
	if (logical_ch_pool_ptr->transport_ch_qm_info_ptr != OPC_NIL)
		{
		/* Step through queues and remove/destroy each packet	*/
		/* along with its associated ICI.						*/
		while (logical_ch_pool_ptr->num_pks_enqueued > 0)
			{
			destroy_pkptr = umts_logical_ch_pk_dequeue (logical_ch_pool_ptr);

			destroy_iciptr = op_pk_ici_get (destroy_pkptr);
			if (destroy_iciptr != OPC_NIL)
				op_ici_destroy (destroy_iciptr);
		
			op_pk_destroy (destroy_pkptr);
			}
		}
		
	/* Also flush WAIT queue.									*/
	if (logical_ch_pool_ptr->wait_buffer_hndl != OPC_NIL)
		{
		while (oms_buffer_num_packets_get (logical_ch_pool_ptr->wait_buffer_hndl) > 0)
			{
			destroy_pkptr = oms_buffer_pk_dequeue (logical_ch_pool_ptr->wait_buffer_hndl, OmsC_Buffer_Position_Head, op_sim_time ());

			destroy_iciptr = op_pk_ici_get (destroy_pkptr);
			if (destroy_iciptr != OPC_NIL)
				op_ici_destroy (destroy_iciptr);
		
			op_pk_destroy (destroy_pkptr);
			}
		}
		
	FOUT;
	}

void
umts_logical_ch_pool_buffers_destroy (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr)
	{
	FIN (umts_logical_ch_pool_buffers_destroy (logical_ch_pool_ptr));

	if (logical_ch_pool_ptr != OPC_NIL)
		{
		if (logical_ch_pool_ptr->logical_ch_array != OPC_NIL)
			{
			op_prg_mem_free (logical_ch_pool_ptr->logical_ch_array);
			logical_ch_pool_ptr->logical_ch_array = OPC_NIL;
			}

		if (logical_ch_pool_ptr->logical_ch_to_queue_index_array != OPC_NIL)
			{
			op_prg_mem_free (logical_ch_pool_ptr->logical_ch_to_queue_index_array);
			logical_ch_pool_ptr->logical_ch_to_queue_index_array = OPC_NIL;
			}
		
		/* Destroy OMS_QM.										*/
//		if (logical_ch_pool_ptr->transport_ch_qm_info_ptr != OPC_NIL)
		
		/* Destroy wait buffer.									*/
		if (logical_ch_pool_ptr->wait_buffer_hndl != OPC_NIL)
			{
			oms_buffer_destroy (logical_ch_pool_ptr->wait_buffer_hndl);
			logical_ch_pool_ptr->wait_buffer_hndl = OPC_NIL;
			}
		}
	
	FOUT;
	}

Boolean
umts_logical_ch_logical_queues_are_empty (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr)
	{
	Boolean	is_empty	= OPC_TRUE;
	
	FIN (umts_logical_ch_logical_queues_are_empty (logical_ch_pool_ptr));

	if (logical_ch_pool_ptr->num_pks_enqueued > 0)
		is_empty = OPC_FALSE;
	else
		is_empty = OPC_TRUE;

	FRET (is_empty);
	}

Boolean
umts_logical_ch_wait_queue_is_empty (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr)
	{
	Boolean	is_empty	= OPC_TRUE;

	FIN (umts_logical_ch_wait_queue_is_empty (logical_ch_pool_ptr));

	if (logical_ch_pool_ptr->wait_buffer_hndl != OPC_NIL &&
		oms_buffer_num_packets_get (logical_ch_pool_ptr->wait_buffer_hndl) > 0)
		is_empty = OPC_FALSE;
	else
		is_empty = OPC_TRUE;

	FRET (is_empty);
	}

/**** OMS_QM CALLBACKS ****/
void
umts_logical_ch_qm_attr_get (OmsT_Qm_Queue_Pool *pool_ptr, int attr_type, int q_index, double *return_value_dbl)
	{
	UmtsT_Logical_Ch_Info*	logical_ch_info_ptr	= OPC_NIL;
	
	/** This is a call-back function used by the Oms_Qm package	**/
	/** in order to obtain the values of some queue parameters	**/
	/** maintained under a user defined data structure.			**/
	FIN (umts_logical_ch_qm_attr_get (OmsT_Qm_Queue_Pool *pool_ptr, int attr_type, int q_index, double *return_value_dbl));
	
	/* Access the configuration record of the queue of interest.*/
	logical_ch_info_ptr = (UmtsT_Logical_Ch_Info*) pool_ptr->attributes_ptr->queue_configuration [q_index];
	
	/* Populate the return value based on requested information.*/
	switch (attr_type)
		{
		case OmsC_Qm_Weight:
			*return_value_dbl = logical_ch_info_ptr->weight;		
			break;

		case OmsC_Qm_Max_Size:
			*return_value_dbl = (double) (OmsC_Buffer_Infinite);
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

OmsT_Buffer_Insert 
umts_logical_ch_qm_enqueue_test (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr, Packet* pkptr, OmsT_Qm_Pkt_Info PRG_ARG_UNUSED (qm_pkt_info))
	{
	/** This call-back function simply checks whether the queue	**/
	/** has enough buffer space to enqueue the current packet.	**/
	/** Using infinite sized queues, so there is always space.	**/
	FIN (umts_logical_ch_qm_enqueue_test (qm_info, q_info_ptr, pkptr, qm_pkt_info));
	
	FRET (OmsC_Buffer_Insert_After);
	}

Boolean 
umts_logical_ch_qm_dequeue_test (OmsT_Qm_Queue_Info* q_info_ptr)
	{
	/** No specific test is performed when the packet are		**/
	/** dequeued. Hence, this call-back function simply returns	**/
	/** OPC_TRUE besides setting previous packet's departure 	**/
	/** time.													**/
	FIN (umts_logical_ch_qm_dequeue_test (q_info_ptr));
	
	/* Set the departure time of the previous packet as the		*/
	/* current time so that end of service time of the current	*/
	/* packet computed correctly (if calculated at all).		*/
	q_info_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->prev_pkt_departure_time = op_sim_time ();
	
	FRET (OPC_TRUE);
	}

double
umts_logical_ch_qm_dequeue_time_get (OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info), double curr_time, double PRG_ARG_UNUSED (prev_dep_time))
	{
	/** This call-back function simply returns the current time	**/
	/** as the dequeue time since no additional delays are		**/
	/** involved with dequeue operation.						**/
    FIN (umts_logical_ch_qm_dequeue_time_get (qm_info, curr_time, prev_dep_time));

	FRET (curr_time);	
	}

double
umts_logical_ch_qm_service_time_get (OmsT_Qm_Info* qm_info, Packet* pkptr)
	{
	/** This call-back function computes the transmission time	**/
	/** of the currently dequeued packet by the port's MAC.		**/
	/** Just return 0, since processing time is handled 		**/
	/**	elsewhere.												**/
	FIN (umts_logical_ch_qm_service_time_get (qm_info, pkptr));
	
	/* Return MAC's expected service time.						*/
 	FRET (0.0);
	}

Boolean
umts_logical_ch_qm_micro_sim_disable (OmsT_Qm_Queue_Info* PRG_ARG_UNUSED (qinfo_ptr))
	{
	/** Currently the QoS functionality doesn't support			**/
	/** background traffic. Hence, return FALSE.				**/
	FIN (umts_logical_ch_qm_micro_sim_disable (OmsT_Qm_Queue_Info* qinfo_ptr));

	FRET (OPC_FALSE);
	}

int
umts_logical_sig_ch_mapping_check (PrgT_String_Hash_Table * mapping_htable_ptr, Packet * pkptr)
	{
	int 	mt 				= UmtsC_Message_Id_Not_Set;
	Ici * 	pdu_iciptr 		= OPC_NIL;
	int * 	queue_index_ptr = OPC_NIL;
	char 	key [64];
	
	/** This function decides the logical signaling channle 	**/
	/** (queue) id accordiing to the signaling packet type.		**/
	FIN (umts_logical_sig_ch_mapping_check (mapping_htable_ptr, pkptr));
	
	/* Sanity check.											*/
	if (mapping_htable_ptr == OPC_NIL ||
		pkptr == OPC_NIL)
		FRET (UMTSc_LOG_SIG_QUEUE_UNDEFINED);
		
	pdu_iciptr = op_pk_ici_get (pkptr);
	if (op_ici_attr_exists (pdu_iciptr, "message_type"))
		op_ici_attr_get (pdu_iciptr, "message_type", &mt);
	else
		op_pk_nfd_get (pkptr, "message_id", &mt);
	if (mt > UmtsC_Message_Id_Not_Set)
		{
		/* Construct key value from message type.				*/
		if (mt >= UmtsC_Gmm_Service_Request && mt <= UmtsC_Gmm_Service_Reject)
			{
			/* GMM Service.										*/
			sprintf (key, "%d:%d", UmtsC_Gmm_Service_Request, UmtsC_Gmm_Service_Reject);
			}
		else if (mt >= UmtsC_Gsm_Activate_PDP_Request && mt <= UmtsC_Gsm_Request_PDP_Activation_Reject)
			{
			/* PDP COntext Activation.							*/
			sprintf (key, "%d:%d", UmtsC_Gsm_Activate_PDP_Request, UmtsC_Gsm_Request_PDP_Activation_Reject);
			}
		else if (mt >= UmtsC_Gsm_Modify_PDP_Request_To_UE && mt <= UmtsC_Gsm_Modify_PDP_Reject)
			{
			/* PDP Context Modificaiton.						*/
			sprintf (key, "%d:%d", UmtsC_Gsm_Modify_PDP_Request_To_UE, UmtsC_Gsm_Modify_PDP_Reject);
			}
		else if (mt >= UmtsC_Rrc_RB_Setup && mt <= UmtsC_Rrc_RB_Setup_Failure)
			{
			/* RB Setup.										*/
			sprintf (key, "%d:%d", UmtsC_Rrc_RB_Setup, UmtsC_Rrc_RB_Setup_Failure);
			}
		else if (mt >= UmtsC_Rrc_RB_Release && mt <= UmtsC_Rrc_RB_Release_Failure)
			{
			/* RB Release.										*/
			sprintf (key, "%d:%d", UmtsC_Rrc_RB_Release, UmtsC_Rrc_RB_Release_Failure);
			}
		else if (mt >= UmtsC_Rrc_RB_Reconfig && mt <= UmtsC_Rrc_RB_Reconfig_Failure)
			{
			/* RB Modify.										*/
			sprintf (key, "%d:%d", UmtsC_Rrc_RB_Reconfig, UmtsC_Rrc_RB_Reconfig_Failure);
			}
		else if (mt >= UmtsC_Rrc_Active_Set_Update && mt <= UmtsC_Rrc_Active_Set_Update_Complete)
			{
			/* Active Set Update.								*/
			sprintf (key, "%d:%d", UmtsC_Rrc_Active_Set_Update, UmtsC_Rrc_Active_Set_Update_Complete);
			}
		else if (mt >= UmtsC_Rrc_Phy_Chnl_Reconfigure && mt <= UmtsC_Rrc_Phy_Chnl_Reconfigure_Complete)
			{
			/* Physical Channel Reconfiguraiton.				*/
			sprintf (key, "%d:%d", UmtsC_Rrc_Phy_Chnl_Reconfigure, UmtsC_Rrc_Phy_Chnl_Reconfigure_Complete);
			}
		else if (mt == UmtsC_Rrc_Measurement_Report)
			{
			/* Measurement Report.								*/
			sprintf (key, "%d:%d", UmtsC_Rrc_Measurement_Report, UmtsC_Rrc_Measurement_Report);
			}
		else
			FRET (UMTSc_LOG_SIG_QUEUE_UNDEFINED);
		
		queue_index_ptr = (int *) prg_string_hash_table_item_get (mapping_htable_ptr, key);
		if (queue_index_ptr != OPC_NIL)
			FRET (*queue_index_ptr);	
		}	
	
	FRET (UMTSc_LOG_SIG_QUEUE_UNDEFINED);
	}

PrgT_String_Hash_Table *
umts_logical_sig_ch_mapping_create (UmtsT_Logical_Channel_Pool * logical_sig_ch_pool_ptr, int num_logical_sig_chs_on_ue, int ue_index)
	{
	UmtsT_Logical_Ch_Info * 	logical_sig_ch_info_ptr = OPC_NIL;
	PrgT_String_Hash_Table * 	mapping_htable_ptr 	= OPC_NIL;
	int 						ch_index, msg_index, num_sig_proc = 0;
	void * 						dummy_ptr;
	char 						key [64];
	char 						sig_proc_name [128];
	
	/** This fuction creates the mapping between UMTS signaling	**/
	/** messages and logical signaling channels (queues).		**/
	FIN (umts_logical_sig_ch_mapping_create (logical_sig_ch_pool_ptr, num_logical_sig_chs_on_ue, ue_index));
	
	/* Sanity check.											*/
	if (logical_sig_ch_pool_ptr == OPC_NIL ||
		logical_sig_ch_pool_ptr->logical_ch_to_queue_index_array == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Create the hash table.									*/
	mapping_htable_ptr = prg_string_hash_table_create (30, 10);
	if (mapping_htable_ptr == OPC_NIL)
		FRET (OPC_NIL);	
	
	/* Set up the mappings one channel by one channel.			*/
	for (ch_index = 0; ch_index < num_logical_sig_chs_on_ue; ch_index++)
		{			
		logical_sig_ch_info_ptr = global_logical_sig_chs_by_ue [ue_index].logical_ch_info_array [ch_index];
		if (logical_sig_ch_info_ptr == OPC_NIL)
			continue;
			
		for (msg_index = 0; msg_index < logical_sig_ch_info_ptr->num_supported_signal_procs ; msg_index++)
			{								
			switch (logical_sig_ch_info_ptr->supported_singal_proces_array [msg_index])
				{
				case 0:
					{
					/* GMM Service.								*/
					sprintf (key, "%d:%d", UmtsC_Gmm_Service_Request, UmtsC_Gmm_Service_Reject);
					sprintf (sig_proc_name, "Service");
					break;
					}
				case 1:
					{
					/* PDP COntext Activation.					*/
					sprintf (key, "%d:%d", UmtsC_Gsm_Activate_PDP_Request, UmtsC_Gsm_Request_PDP_Activation_Reject);
					sprintf (sig_proc_name, "PDP COntext Activation");
					break;
					}
				case 2:
					{
					/* PDP Context Modificaiton.				*/
					sprintf (key, "%d:%d", UmtsC_Gsm_Modify_PDP_Request_To_UE, UmtsC_Gsm_Modify_PDP_Reject);
					sprintf (sig_proc_name, "PDP Context Modificaiton");
					break;
					}
				case 3:
					{
					/* RB Setup.								*/
					sprintf (key, "%d:%d", UmtsC_Rrc_RB_Setup, UmtsC_Rrc_RB_Setup_Failure);
					sprintf (sig_proc_name, "RB Setup");
					break;
					}
				case 4:
					{
					/* RB Release.								*/
					sprintf (key, "%d:%d", UmtsC_Rrc_RB_Release, UmtsC_Rrc_RB_Release_Failure);
					sprintf (sig_proc_name, "RB Release");
					break;
					}
				case 5:
					{
					/* RB Modify.								*/
					sprintf (key, "%d:%d", UmtsC_Rrc_RB_Reconfig, UmtsC_Rrc_RB_Reconfig_Failure);
					sprintf (sig_proc_name, "RB Modify");
					break;
					}
				case 6:
					{
					/* Active Set Update.						*/
					sprintf (key, "%d:%d", UmtsC_Rrc_Active_Set_Update, UmtsC_Rrc_Active_Set_Update_Complete);
					sprintf (sig_proc_name, "Active Set Update");
					break;
					}
				case 7:
					{
					/* Physical Channel Reconfiguraiton.		*/
					sprintf (key, "%d:%d", UmtsC_Rrc_Phy_Chnl_Reconfigure, UmtsC_Rrc_Phy_Chnl_Reconfigure_Complete);
					sprintf (sig_proc_name, "Physical Channel Reconfiguraiton");
					break;
					}
				case 8:
					{
					/* Measurement Report.						*/
					sprintf (key, "%d:%d", UmtsC_Rrc_Measurement_Report, UmtsC_Rrc_Measurement_Report);
					sprintf (sig_proc_name, "Measurement Report");
					break;
					}
				default:
					{
					continue;
					}
				}
			
			/* Check if this signaling procedure has been 	*/
			/* mapped to a logical signaling channel before.*/
			if (prg_string_hash_table_item_get (mapping_htable_ptr, key) != OPC_NIL)
			    {
			    /* A previous mapping exists, ignore this   */
			    /* mapping. Write a log entry to inform the */
			    /* user.                                    */
			    op_prg_log_entry_write (logical_sig_ch_info_ptr->logical_ch_config_log_handle,
					"WARNING(S):\n"
					"	A duplicate mapping of signaling procedure			\n"
					"	\"%s\"\n"
					"	was detected on the logcial signaling channel \"%s\"\n"
					"	on UE \"%s\". This signaling procedure was already 	\n"
					"	mapped to a logical signaling channel on this UE.	\n"
					"\n"
					"SUGGESTION(S):\n"
					"	Make sure that each signaling procedure is uniquely \n"
					"	mapped to a signal logical channel.					\n"
					"\n"
					"EFFECT(S):\n"
					"	This new mapping will be ignored.					\n",
					sig_proc_name, logical_sig_ch_info_ptr->name, logical_sig_ch_info_ptr->ue_name);
				}
			else
			    {
				/* Add a new mapping.						*/
				prg_string_hash_table_item_insert (mapping_htable_ptr, key,
					&(logical_sig_ch_pool_ptr->logical_ch_to_queue_index_array [logical_sig_ch_info_ptr->index]), &dummy_ptr);
					
				num_sig_proc++;
				}
			}
		}
			
	/* Any unmapped signal procedures will have the highest 	*/
	/* priority as GPRS Attach message. Write a log entry to    */
	/* inform the user.                                         */
	if (num_sig_proc > 0 && num_sig_proc < 9)
		{
		logical_sig_ch_info_ptr = global_logical_sig_chs_by_ue [ue_index].logical_ch_info_array [0];
		
		op_prg_log_entry_write (logical_sig_ch_info_ptr->logical_ch_config_log_handle,
				"WARNING(S):\n"
				"	Some signaling procedures are not mapped to any 	\n"
				"	logical signaling channels on UE \"%s\".            \n"
				"\n"
				"SUGGESTION(S):\n"
				"	Make sure such behavior is expected. Otherwise, 	\n"
				"	please map those signaling procedures to logical    \n"
				"	signaling channels.									\n"
				"\n"
				"EFFECT(s):\n"
				"	Unmapped signaling procedures will not participate 	\n"
				"	in the configured queuing/scheduling and will be 	\n"
				"	directly sent to transport channel.                 \n",
				logical_sig_ch_info_ptr->ue_name);
		}
	else if (num_sig_proc <= 0)
		{
		/* No valid logical channel defintions. Free the memeory.*/
		prg_string_hash_table_free (mapping_htable_ptr);
		mapping_htable_ptr = OPC_NIL;
		}
	
	FRET (mapping_htable_ptr);
	}
