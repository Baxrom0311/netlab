/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_qm.ex.c (185032 bytes, 5376 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Opnet Model Support package	*/
/* Queue Management sub-package	*/
/* oms_qm.ex.c					*/
 
/****************************************/
/*  	 Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* If the number of data points increase beyond  */
/* max size, write the first dump_limit data pts */
/* to the statistic handles.					 */
#define	OMSC_QM_STATS_LIST_THRESHOLD  100
#define	OMSC_QM_STATS_DUMP_LIMIT	  50
 	 
/* -------- (SECTION_INC) Include Directives -------- */
#include <oms_qm.h>
#include <oms_tan.h>

/* Dependents on oms_qm.h */
#include <ip_qos_support.h>
#include <oms_micro_sim.h>
#include <mpls_support.h> 

/* ---- (SECTION_GBL)	Global variables to this file --- */
static Boolean	convergence_info_read = OPC_FALSE;
static double   gbl_mean_value_tolerance = 0.0;
static double   gbl_std_dev_value_tolerance = 0.0;
static int      gbl_cnvg_interval_incr_limit = MAX_INTVL_INCR;

/* ---- (SECTION_GBLALL)	Global variables to all files --- */
OmsT_Qm_Property_Definition		IP_QOS_DEFAULT_PROPERTY;

/* Table to maintain architecture specific functions */
OmsT_Qm_Arch_Void_Func OmsI_Arch_Specific_Func_Table [OmsC_Qm_Max_Arch_Types] [OmsC_Qm_Max_Arch_Func_Types];

/* Table to maintain Qscheme specific functions */
OmsT_Qm_Qscheme_Void_Func OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Max_Queuing_Schemes] [OmsC_Qm_Max_Qscheme_Func_Types];

/* ---- (SECTION_LP) Local Prototypes ---- */
static void
oms_qm_qscheme_specific_functions_register (void);

static int
oms_qm_queue_select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* main_qpool_ptr, 
	OmsT_Qm_Queue_Pool** sel_qpool_pptr);

static void
oms_qm_pool_transition (OmsT_Qm_Queue_Pool* prev_qpool_ptr, OmsT_Qm_Queue_Pool* cur_qpool_ptr);

static int
oms_qm_container_is_empty (OmsT_Qm_Queue_Pool* qpool_ptr, int queue_id);

static double 
oms_qm_finish_time_compute (int queue_id, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Pool* qpool_ptr);

static void
Oms_Qm_Incoming_Packet_Handler(Packet* pkptr, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Pool* qpool_ptr, int enqueue_q_id, OmsT_Qm_Pkt_Info pkt_info);

static int
oms_qm_pool_index_get (OmsT_Qm_Queue_Pool* cur_pool_ptr, 
	OmsT_Qm_Queue_Pool* parent_pool_ptr);


/* static double		oms_qm_element_size_get (void* elem_ptr);
static void			oms_qm_element_destroy (void* elem_ptr);
static const char * oms_qm_element_trace_set (void * elem_ptr);*/

/** Statistics related procedures **/
static void
oms_qm_statistics_transfer (OmsT_Qm_Info * qm_info);

static void
oms_qm_statistics_store_core (Pmohandle pmh, double stat_time, double value, 
	List* value_lptr, OmsT_Dim_Stat_Handle shandle, Boolean write_zero_after_value);

EXTERN_C_BEGIN
/* --------------------------------------------------------*/
/* Static Functions in OMS_QM that need extern C treatment */
/* --------------------------------------------------------*/
static void
oms_qm_statistics_transfer_core (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* data_ptr, Boolean* break_cond_ptr);	

static void
oms_qm_max_arrvl_rate_find (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* data_ptr, Boolean* break_cond_ptr);

static void 
oms_qm_per_q_convergence_stats_init (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* PRG_ARG_UNUSED (data_ptr), Boolean* PRG_ARG_UNUSED (break_cond_ptr));

static void
oms_qm_random_t_snapshot (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* action_time_ptr, Boolean* PRG_ARG_UNUSED (break_cond_ptr));
static void
oms_qm_convergence_check_core (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* data_ptr, Boolean* break_cond_ptr);
static void
oms_qm_per_q_convergence_params_compute (OmsT_Qm_Queue_Info* updt_q_info_ptr,
	void* q_with_three_data_points, Boolean* break_cond_ptr);
static void
oms_qm_per_q_convergence_params_reset (OmsT_Qm_Queue_Info* updt_q_info_ptr,
	void* q_with_three_data_points, Boolean* break_cond_ptr);

static void
oms_qm_end_of_sim_stats_write (void* qpool_ptr1, int q_id);
EXTERN_C_END

/*** MICRO-SIM AND CONVERGENCE RELATED PROCEDURES ***/
static void
oms_qm_mu_sim_perform_from_enq (Packet* pkptr, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Info* q_info_ptr, double current_time, int enqueue_q_id, Boolean pk_bgutil_flag_set);

static void
oms_qm_mu_sim_perform_from_deq (OmsT_Qm_Info* qm_info, double current_time);

static void
oms_qm_convergence_stats_init (OmsT_Qm_Info* qm_info, double current_time);

static Boolean
oms_qm_convergence_parameters_compute (OmsT_Qm_Info* qm_info, double action_time);

static void
oms_qm_nl_covergence_forced	(void);


/*  ----------- External Functions ------------------ */

OMSC_EXPORT OmsT_Qm_Info *
Oms_Qm_Info_Create (int interface_index, double speed, 
	OmsT_Qm_Info_Assign_Func_Ptr assign_function_ptr,
	OmsT_Buffer_Pool_Handle buffer_pool, OmsT_Qm_Queuing_Scheme q_scheme,
	Prohandle qm_invoker_prohandle, OmsT_Qm_Arch_Type qm_client_type,
	void* arch_info)
	{
	static Pmohandle	qm_info_pmh = OPC_PMO_INVALID;	
	OmsT_Qm_Info *		qm_info = OPC_NIL;
	char				intf_name [64];
	OmsT_Bgutil_Traf_Config_Info*   traf_config_info_ptr = OPC_NIL;
	
	/** This function initializes the structure OmsT_Qm_info		**/
	/** at the beginning. Global attributes such as the maximum		**/
	/** number of buffered packets are put in this structure.		**/
	/** It is in charge of creating the structure to store the		**/
	/** packets.													**/
	/** This function is not protocol specific, but calls another	**/
	/** which is. That's why a function pointer is passed.			**/
	FIN (Oms_Qm_Info_Create (interface_index, speed, assign_function_ptr, buffer_pool));

	/* Register queueing scheme specific functions in a global table */
	oms_qm_qscheme_specific_functions_register ();
	
	sprintf (intf_name, "Interface #%d", interface_index);	
	
	if (qm_info_pmh == OPC_PMO_INVALID)
		{
		qm_info_pmh = op_prg_pmo_define ("OMS_QM (qm_info)", sizeof (OmsT_Qm_Info), 20);
		
		if (qm_info_pmh == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define OMS_QM (qm_info)", intf_name);
		}
	
	/* Initialization of the structure OmsT_Qm_Info.		*/
	qm_info = (OmsT_Qm_Info *) op_prg_pmo_alloc (qm_info_pmh);

	/* If the memory allocation failed the simulation ends.	*/
	if (qm_info == OPC_NIL)
		{
		oms_qm_error ("Unable to allocate memory for the structure qm_info for", intf_name);
		}

	/* Initialize the members of this data structure */
	qm_info->child_queue_pool_ptr	= OPC_NIL;
	qm_info->default_queue_pool_ptr	= OPC_NIL;
	qm_info->qpool_in_service_ptr	= OPC_NIL;
	qm_info->buffer_pool_handle		= OPC_NIL;

	qm_info->arch_type				= qm_client_type; 	
	qm_info->arch_info				= arch_info;
	qm_info->interface_index        = interface_index;
	qm_info->layer_type_ptr         = OPC_NIL;
	qm_info->service_rate			= OMSC_UNCOMPUTED;
	qm_info->max_buffer_size		= OMSC_UNCOMPUTED;
	qm_info->rsvp_flag				= OPC_FALSE;
	qm_info->processor_busy			= OPC_FALSE;
	qm_info->static_bg_scaling_ratio = 1.0;
	qm_info->prev_pkt_departure_time= 0.0; /* This should be ZERO */
	qm_info->iface_bgutil_active	= OPC_FALSE;
	qm_info->queue_processing_scheme= q_scheme;

	qm_info->signal					= OmsC_Qm_Invalid_Signal;	
	qm_info->invoker_prhandle		= qm_invoker_prohandle;
	qm_info->sending_packet_ptr		= OPC_NIL;

	qm_info->mu_sim_info_ptr		= OPC_NIL;
    qm_info->static_util_ptr		= OPC_NIL;
	
	/* Create queue pools and queues for this interface/port using user		*/
	/* configured attribute values.											*/
	/* These attributes are protocol-specific, which explain why we use a	*/
	/* function pointer to initialize the structure.						*/
	assign_function_ptr (interface_index, speed, qm_info, buffer_pool);

	/* Read tolerance ranges from bgutil utility node */
	if (convergence_info_read == OPC_FALSE)
		{
		convergence_info_read = OPC_TRUE;
		
	  	/* Store information in a global data 	*/
		/* structure declared by oms_bgutil.	*/	
		traf_config_info_ptr = oms_bgutil_config_info_retrieve ();
		
		/* Store the tolerance percentages in variables, global */
		/* to this file. All queuing systems in a network will	*/
		/* use these values for convergence detection.			*/
		gbl_mean_value_tolerance 	= traf_config_info_ptr->mean_tolerance;
		gbl_std_dev_value_tolerance = traf_config_info_ptr->std_dev_tolerance;
		
		/* Store also the "number of convergence attempts" global parameter. */
		gbl_cnvg_interval_incr_limit = traf_config_info_ptr->cnvg_intvl_incr_limit;
		}
	
	/* Returns the structure qm_info with all the information concerning the*/
	/* the queues for one interface.										*/
	FRET (qm_info);
	}

static void
oms_qm_qscheme_specific_functions_register (void)
	{
	static	Boolean qscheme_funcs_regd = OPC_FALSE;
	
	/* Register functions in a global table. Perform only once in a simulation.	*/
	/* These functions are invoked to perform queue scheme specific functions.	*/
	FIN (oms_qm_qscheme_specific_functions_register (void));
	
	if (!qscheme_funcs_regd)
		{
		qscheme_funcs_regd = OPC_TRUE;
		
		/* Functions specific to FIFO */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_FIFO_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_FIFO_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_FIFO_Queue_Select;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_FIFO_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_FIFO_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_FIFO_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_FIFO_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_FIFO_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		

		/* Functions specific to PQ */

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Priority_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Priority_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Pq_Queue_Select;

		/* Function to create structure to store LLQ metering mechanism state. */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Priority_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Pq_Vars_Create;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Priority_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Priority_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Priority_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Priority_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Pq_Vars_Delete;
		
		
		/* Functions specific to CQ */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Custom_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Custom_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Cq_Queue_Select;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Custom_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Custom_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Cq_Vars_Init;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Custom_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Cq_Vars_Update_Deq;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Custom_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Custom_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		

		/* Functions specific to WFQ */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WFQ_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Wfq_Pkt_Deq_Complete;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WFQ_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Wfq_Queue_Select;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WFQ_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Wfq_Vars_Create;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WFQ_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Wfq_Vars_Init;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WFQ_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Wfq_Vars_Update_Deq;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WFQ_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) oms_qm_wfq_virtual_clock_adjust_on_enq;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WFQ_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_Wfq_Vars_Delete;
		
		
		/* Functions specific to RR */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_RR_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_RR_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_RR_Queue_Select;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_RR_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_RR_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_RR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_RR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_RR_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		/* Functions specific to WRR */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WRR_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WRR_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_WRR_Queue_Select;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WRR_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_WRR_Vars_Create;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WRR_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_WRR_Vars_Init;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_WRR_Vars_Update_Deq;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_WRR_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		/* Functions specific to DWRR */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_DWRR_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_DWRR_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Queue_Select;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_DWRR_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Create;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_DWRR_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Init;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_DWRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Update_Deq;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_DWRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_DWRR_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		/* Functions specific to MDRR */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MDRR_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MDRR_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Queue_Select;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MDRR_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Create;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MDRR_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Init;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MDRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Update_Deq;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MDRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MDRR_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		/* Functions specific to MWRR */
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MWRR_Queuing][OmsC_Qm_Pkt_Deq_Complete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MWRR_Queuing][OmsC_Qm_Queue_Select]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Queue_Select;
		
		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MWRR_Queuing][OmsC_Qm_Qscheme_Vars_Create]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Create;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MWRR_Queuing][OmsC_Qm_Qscheme_Vars_Init]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Init;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MWRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Deq]
			= (OmsT_Qm_Qscheme_Void_Func) Oms_Qm_XXRR_Vars_Update_Deq;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MWRR_Queuing][OmsC_Qm_Qscheme_Vars_Update_Enq]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;

		OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_MWRR_Queuing][OmsC_Qm_Qscheme_Vars_Delete]
			= (OmsT_Qm_Qscheme_Void_Func) OPC_NIL;
		}
			
	FOUT;
	}


OMSC_EXPORT void
Oms_Qm_Packet_Process (Packet *pkptr, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Classifier_Func_Ptr classify_func_ptr, 
	OmsT_Qm_Queue_Pool** sel_pool_pptr, int *enqueue_id_ptr)			  	        
	{	
	OmsT_Qm_Queue_Pool*		qpool_ptr = OPC_NIL;
	OmsT_Qm_Pkt_Info		pkt_info;	
	int						enq_id = OMSC_UNASSIGNED;
	
	/** This functions determines classifier function	**/
	/** and dispatches the packer to respective enqueue	**/
	/** procedures.										**/	
	FIN (Oms_Qm_Packet_Process (<args>));
	
	switch (qm_info->queue_processing_scheme)
		{
		case OmsC_Qm_FIFO_Queuing:
		case OmsC_Qm_Priority_Queuing:
		case OmsC_Qm_Custom_Queuing:
		case OmsC_Qm_WFQ_Queuing:
		case OmsC_Qm_WRR_Queuing:
		case OmsC_Qm_RR_Queuing:
		case OmsC_Qm_DWRR_Queuing:
		case OmsC_Qm_MDRR_Queuing:
		case OmsC_Qm_MWRR_Queuing:	
			{
			qpool_ptr = qm_info->child_queue_pool_ptr;
			
			/* Find the queue/pool to which this packet belongs */
			pkt_info = classify_func_ptr (pkptr, &qpool_ptr, &enq_id);
			
			*enqueue_id_ptr = enq_id;

			if (enq_id == OMSC_UNASSIGNED)
				{
				/* Do not perform any further action	*/
				/* if a queue was not selected.			*/
				qm_info->signal = OmsC_Qm_Dropped_Packet;
				break;
				}
			
			/* Based on processor status, enqueue or send the packet */
			/* Use the queue pool obtained from classifier results.	 */
			Oms_Qm_Incoming_Packet_Handler (pkptr, qm_info, 
				qpool_ptr, enq_id, pkt_info);						

			/* Update queuing scheme specific variables on enqueue */
			if (OMS_QSCHEME_VARS_UPDATE_ENQ_FUNC (qm_info->queue_processing_scheme) != OPC_NIL)
				(OMS_QSCHEME_VARS_UPDATE_ENQ_FUNC (qm_info->queue_processing_scheme))
					(pkptr, qm_info, qpool_ptr, enq_id);
		
			break;
			}

		case OmsC_Qm_No_Queuing:
			{
			qm_info->signal = OmsC_Qm_Send_Packet;
			break;
			}
		default:
			break;
		}
	
	*(sel_pool_pptr) = qpool_ptr;
	
	FOUT;	
	}


static void
Oms_Qm_Incoming_Packet_Handler (Packet* pkptr, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Pool* qpool_ptr, int enqueue_q_id, OmsT_Qm_Pkt_Info pkt_info)
	{
	double		current_time;
	Ici*		oms_qm_ici_ptr = OPC_NIL;
	int			insert_ok;
	double		insertion_time;	
	Boolean		pk_bgutil_flag_set = OPC_FALSE;
#ifndef	OPD_NO_DEBUG
	Boolean		qm_trace_active = OPC_FALSE;
	Boolean		mu_sim_trace_active = OPC_FALSE;
	char		qm_trace [64], mu_sim_trace [64];
	char		disp_string1 [256], disp_string2 [256];
#endif
	
	OmsT_Qm_Queue_Info *q_info_ptr = OPC_NIL;
	
	/** Function to handle incoming packets. Also perform micro-sim **/
	/**  and update background traffic information if necessary.	**/		
	FIN (Oms_Qm_Incoming_Packet_Handler(pkptr, qm_info, qpool_ptr, enq_id, pkt_info));
	
	/* Cache some of the frequently used variables */
	insertion_time 			= current_time = op_sim_time ();
	oms_qm_ici_ptr 			= op_pk_ici_get (pkptr);
	q_info_ptr 				= qpool_ptr->queue_info_parray[enqueue_q_id];

	/* If this is a bgutil packet, update the pkt_info structure appropriately	*/
	if (op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
		{
		q_info_ptr->pkt_info = pkt_info;
		
		/* Also set the corresponding flag so that we don't check	*/
		/* the packet for the same thing again.						*/
		pk_bgutil_flag_set = OPC_TRUE;
		}
	
#ifndef	OPD_NO_DEBUG
	/* Check whether any ODB traces are active?				*/
	sprintf (qm_trace, "oms_qm_%d", qm_info->interface_index);
	sprintf (mu_sim_trace, "micro_sim_%d", qm_info->interface_index);
	
	qm_trace_active  = LTRACE_QM || 
		op_prg_odb_ltrace_active (qm_trace);
	
	mu_sim_trace_active = LTRACE_MICRO_SIM ||
		op_prg_odb_ltrace_active (mu_sim_trace);
#endif
	
	/* Initialize mu-sim variables if necessary and perform */
	/* micro-simulation before enqueuing a packet.			*/
	oms_qm_mu_sim_perform_from_enq (pkptr, qm_info, q_info_ptr, 
		current_time, enqueue_q_id, pk_bgutil_flag_set);
	
	/* Irrespective of processor status, enqueue the packet in the buffer */		
	insert_ok = Oms_Qm_Packet_Enqueue (pkptr, qm_info, q_info_ptr, 
		pkt_info, current_time, enqueue_q_id);	

	if (insert_ok == OPC_FALSE)
		{
		/* In case of buffer overflow, inform 		*/
		/* the invoker about packet being dropped.	*/			
		qm_info->signal = OmsC_Qm_Dropped_Packet;

		/* Update statistics */		
		oms_qm_statistics_update (q_info_ptr, -1.0, pkptr, OmsC_Qm_Dropped_Packet);
		
#ifndef	OPD_NO_DEBUG
		if (qm_trace_active || mu_sim_trace_active)
			{
			op_prg_odb_print_major ("Packet dropped due to congestion",
				"or due to insufficient buffer space", OPC_NIL);
			}
#endif
		
		/* Packet will be destroyed by the OMS_QM client */			
		}
	else
		{
		/* Inform the invoker about packet being queued	*/
		qm_info->signal = OmsC_Qm_Queued_Packet;

		/* Update statistics */			
		oms_qm_statistics_update (q_info_ptr, -1.0, pkptr, OmsC_Qm_Queued_Packet);	

		/* The current time is inserted in the ICI. It is the   */
		/* arrival time of the packet which will be used in the */
		/* computation of the queuing delay.					*/
		if (oms_qm_ici_ptr == OPC_NIL)
			{
			oms_qm_error ("OMS_QM", "Packet does not have ICI associated");
			}
		else
			{
			op_ici_attr_set_dbl (oms_qm_ici_ptr, "arrival_time", current_time);		
			op_pk_ici_set (pkptr, oms_qm_ici_ptr);
			}

#ifndef	OPD_NO_DEBUG
		if (qm_trace_active || mu_sim_trace_active)
			{
			sprintf (disp_string1, "Packet enqueued in queue id [%d] at [%f secs]", 
				enqueue_q_id, current_time);
			sprintf (disp_string2, "Size of queue id [%d] is [%f]", 
				enqueue_q_id, oms_buffer_num_elements_get (q_info_ptr->buffer_handle));
			op_prg_odb_print_major ("Real packet is being enqueued", 
				disp_string1, disp_string2, OPC_NIL);
			}					
#endif
		}
	
	FOUT;
	}

OMSC_EXPORT Boolean
Oms_Qm_Packet_Enqueue (Packet* pkptr, OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr,
	OmsT_Qm_Pkt_Info pkt_info, double insert_time, int PRG_ARG_UNUSED (enqueue_q_id))
	{
	/** Enqueues packets in the correct subqueue according to the	**/
	/** criterion described by the passed in function. It also		**/
	/** checks if it is a state of congestion. In this case the		**/
	/** queuing policy to restrain the size of queue is enforced.	**/
	/** It returns a TRUE if the insertion succeeds, FALSE			**/
	/** otherwise.													**/
	FIN (Oms_Qm_Packet_Enqueue (pkptr, qm_info, function_ptr, warning_message, queue_id));

	if ((OMS_ENQ_TEST_FUNC (qm_info->arch_type)) (qm_info, q_info_ptr, pkptr, pkt_info)
			== OmsC_Buffer_Insert_After)
		{
		if (oms_buffer_enqueue (q_info_ptr->buffer_handle, pkptr, OPC_NIL, insert_time)
				!= OmsC_Buffer_Enqueue_Success)
			{
			FRET (OPC_FALSE);
			}
		}
	else
		{
		FRET (OPC_FALSE);
		}

	FRET (OPC_TRUE);
	}

static void
oms_qm_mu_sim_perform_from_enq (Packet* pkptr, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Info* q_info_ptr, double current_time, int enqueue_q_id, Boolean pk_bgutil_flag_set)
	{	
#ifndef	OPD_NO_DEBUG
	char		disp_string1 [128];
#endif	
	int			dequeue_id, enqueue_id;
	double		intrpt_time = 0.0;
	Boolean		processed_tracer_packet = OPC_FALSE;	
	
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr	= OPC_NIL;
	OmsT_Qm_Queue_Pool*		pool_in_service_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool		*sel_pool_ptr, *dequeue_pool_ptr = OPC_NIL;
	
	/** Function to perform micro simulation on the arrival of a packet **/
	/** Micro-simulation is performed from the last time an event (deq,	**/
	/** enq) occured. The interval end-time is marked by q_clock_time &	**/
	/** the progress during micro-sim is marked by q_tick.				**/
	FIN (oms_qm_mu_sim_perform_from_enq (<args>));
		
	/* Attempt to initialize static background utilization. */
	if (qm_info->static_util_ptr != OPC_NIL)
		{
		int 		           default_queue_index;
		OmsT_Qm_Queue_Info*    default_q_info_ptr = OPC_NIL;
		OmsT_Qm_Queue_Pool*	   default_pool_ptr = OPC_NIL;
		
		/* The static background utilization will */
		/* be assigned to the default queue.      */
		
		/* Obtain the default queue pool pointer. */
		default_pool_ptr = qm_info->default_queue_pool_ptr;

		/* Obtain the default queue info. */
		if (default_pool_ptr != OPC_NIL)
			{
			default_queue_index = default_pool_ptr->attributes_ptr->default_queue;
			default_q_info_ptr = default_pool_ptr->queue_info_parray [default_queue_index];
			}
		
		if (default_q_info_ptr != OPC_NIL)
			{	
			/* Initialize queue-specifc micro-sim variables */
			oms_micro_sim_vars_init (qm_info, default_q_info_ptr, current_time);
			
			/* A queue can decide not to support background traffic */
			if (default_q_info_ptr->bgutil_active) 
				{
				double expiration_time;
				OmsT_Bgutil_Routed_State * bgutil_routed_state_ptr;
				
				/* Cache a copy of the bgutil routed state. */
				bgutil_routed_state_ptr = default_q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr;
				
				/* Set the delay layer info in the routed state. */		
				bgutil_routed_state_ptr->delay_layer_info_ptr = qm_info->layer_type_ptr;
		
				/* Set the static utilization scaling ratio. */
				bgutil_routed_state_ptr->table.static_bg_scaling_ratio = qm_info->static_bg_scaling_ratio;
			
				/* Set the static bgutil info in the routed state. */
				bgutil_routed_state_ptr->table.static_util_ptr = qm_info->static_util_ptr;
				
				/* Create local routed flow representing link static background utilization.*/
				expiration_time = oms_bgutil_static_util_table_entry_update (
					&default_q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr->table, 
					current_time, qm_info->service_rate, OmsC_Bgutil_Get_Cur);
		
				if (oms_bgutil_flow_mixing_mode_get (qm_info->arch_type) == OmsC_Bgutil_Mixing_Full) 
					oms_micro_sim_next_pkt_arrv_time_compute (qm_info,
						default_q_info_ptr, current_time, OPC_NIL, "Current", default_queue_index);		
	
				/* Schedule an interrupt at the end of the simulation to update statistics. */
				op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, default_queue_index, 
					oms_qm_end_of_sim_stats_write, default_pool_ptr);
				}
			}
		else
			{
			/* Default queue not found, cannot assign link Background Load. */
			oms_qm_nl_static_bgutil_queue_not_found ();
			}
		
		/* Make sure the static bgutil initilization will */
		/* not be called again for this queuing system.   */
		qm_info->static_util_ptr = OPC_NIL;
		}	
	
	
	/* Check if the packet is a tracer packet */
	if (pkptr!= OPC_NIL && pk_bgutil_flag_set) 
		{
		if (!q_info_ptr->bgutil_active)
			{
			/* Initialize queue-specifc micro-sim variables */
			oms_micro_sim_vars_init (qm_info, q_info_ptr, current_time);
 
			processed_tracer_packet = OPC_TRUE;	
			
			/* A queue can decide not to support background traffic */
			if (q_info_ptr->bgutil_active) 
				{
				if (MU_SIM_TRACE_ACTIVE (qm_info->interface_index)) 
					op_prg_odb_print_major ("Micro Sim Initialized", OPC_NIL);
				
				oms_bgutil_new_tracer_info_update (
					q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr, 
					pkptr, current_time, qm_info->service_rate, OPC_NIL, 
					OPC_NIL, OPC_NIL, OmsC_Bgutil_Get_Cur, OPC_NIL);			
				
				oms_micro_sim_next_pkt_arrv_time_compute (qm_info,
					q_info_ptr, current_time, pkptr, "Current", enqueue_q_id);		
		
	
				/* Schedule an interrupt at the end of the simulation*/
				/* to update statistics from the time tracer packet  */
				/* was received on an output interface.				 */
				op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, enqueue_q_id, 
					oms_qm_end_of_sim_stats_write, q_info_ptr->parent_queue_pool_ptr);
				}
			}

		if (q_info_ptr->bgutil_active)
			{
			/* As a special case, recompute inter-arrival time on arrival */
			/* of a new tracer packet and if previous bgutil had expired. */
			if (q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time == OPC_DBL_INFINITY)		
				oms_micro_sim_next_pkt_arrv_time_compute (qm_info,
					q_info_ptr, current_time, pkptr, "Current", enqueue_q_id);			
			}
		}	

	/* Check if there is at least one background */
	/* traffic flow through this interface.		 */
	if (!qm_info->iface_bgutil_active)
		FOUT;
	
	/**** This queue management has background traffic flows	****/
		
	/* Cache mu-sim information for faster reference */
	mu_sim_info_ptr = qm_info->mu_sim_info_ptr;
	
	/* Set the micro-sim interval start time */
	if (mu_sim_info_ptr->q_state_freeze)
		mu_sim_info_ptr->q_tick = qm_info->prev_pkt_departure_time;
	else
		mu_sim_info_ptr->q_tick = mu_sim_info_ptr->q_clock_time;

	/* Set the micro-sim interval end-time */
	mu_sim_info_ptr->q_clock_time   = current_time;
	
	/* Cache the original queue being serviced */
	pool_in_service_ptr = qm_info->qpool_in_service_ptr;

	/* Set a flag to indicate that   */
	/* we will operate in retro-mode.*/		
	mu_sim_info_ptr->called_by_sue = OPC_TRUE;
	
	/* Initialize flags and counters before starting micro-sim */
	mu_sim_info_ptr->finish_flags = INIT_ALL_FLAGS (mu_sim_info_ptr->finish_flags);
	mu_sim_info_ptr->cnvg_flags   = INIT_ALL_FLAGS (mu_sim_info_ptr->cnvg_flags);
	mu_sim_info_ptr->cvg_intvl_incr_count = 0;
	
	/* Initialize variables required for q_size mean and 	*/
	/* variance computations to achieve convergence.		*/	
	oms_qm_convergence_stats_init (qm_info, current_time); 
	
	if ((oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) > 0) &&
		!(mu_sim_info_ptr->q_state_freeze))
		{
		/* There is an explicit packet in the system, so backfill	*/
		/* this queue with bgutil packets in the time elapsed 		*/
		/* between last event (deq/enq) and now.					*/
		if (q_info_ptr->bgutil_active)
			{
#ifndef	OPD_NO_DEBUG
			if (MU_SIM_TRACE_ACTIVE (qm_info->interface_index))
				{
				sprintf (disp_string1, "Backfilling Queue in queue id [%d]", enqueue_q_id);
				
				op_prg_odb_print_major (disp_string1, OPC_NIL);
				}			
#endif
			oms_micro_sim_queue_backfill (qm_info, q_info_ptr, 
				mu_sim_info_ptr->q_clock_time, q_info_ptr->pkt_info, enqueue_q_id);			
			
			/* Transfer this queue statistics from time-sorted list to stathandles */
			oms_qm_statistics_transfer_core (q_info_ptr, OPC_NIL, OPC_NIL); 
			}
		else
			{
			qm_info->processor_busy = OPC_TRUE;
			}
		}
	else
		{		
		/* There are no explicit packets in the system. 	*/
		/* Update the system (all queues) from the departure*/
		/* time of previous & last explicit packet to now.	*/
		
		if (mu_sim_info_ptr->q_state_freeze)
			{
			/* Reset the freeze flag if was set earlier */
			/* after servicing all explicit packets. 	*/
			mu_sim_info_ptr->q_state_freeze = OPC_FALSE;
			
			if (qm_info->prev_pkt_departure_time <= current_time)
				{
				/* Set the system to be free */
				qm_info->processor_busy = OPC_FALSE;
				}
			}

		/* If the processor is busy already servicing the   */
		/* last packet, dequeued earlier, then do not allow	*/
		/* any departures from this micro-sim interval.		*/
		if (qm_info->processor_busy)
			mu_sim_info_ptr->finish_flags = SET_DEPARTURES_DONE (mu_sim_info_ptr->finish_flags);	
			
#ifndef	OPD_NO_DEBUG
		if (MU_SIM_TRACE_ACTIVE (qm_info->interface_index))
			{
			sprintf (disp_string1,
					"Queue Clock Time = [%f]", mu_sim_info_ptr->q_clock_time);
		
			op_prg_odb_print_major ("Entering SUE", disp_string1, OPC_NIL);
			}
#endif
		
		/* Perform micro simulation from last time an	*/
		/* explicit packet arrived to current time.		*/
		/* Micro simulation interval is between q_tick  */
		/* and q_clock_time. q_tick is updated on every	*/
		/* micro-sim packet departure.					*/
		while (1)				    
			{				
			if (!ARRIVALS_DONE (mu_sim_info_ptr->finish_flags))
				{
				if (MU_SIM_TRACE_ACTIVE (qm_info->interface_index))
					op_prg_odb_print_major ("---------- SYSTEM UPDATE ON ENQUEUE ----------", OPC_NIL);
				
				/* Update the system with next packet arrival. */
				/* Being in micro-sim, obtain the queue where  */
				/* the packet arrived and service the same.	   */
				enqueue_id = oms_micro_sim_system_update (qm_info, &sel_pool_ptr,
					NO_UPDATE_ON_RESIDUAL_WORK);			
				}

			/* Micro simulation will be stopped when 		*/
			/*	1. There are no more arrivals in any queue	*/
			/*		within the micro-sim interval.			*/
			/*	2. There are no more packets to depart or 	*/
			/*		the next departure times of all queues 	*/
			/*		are beyond the micro-sim interval.		*/
			/*	3. The queue sizes have converged.			*/
			if ((ARRIVALS_DONE (mu_sim_info_ptr->finish_flags) && DEPARTURES_DONE (mu_sim_info_ptr->finish_flags)) ||
				(Q_SIZES_CONVERGED (mu_sim_info_ptr->cnvg_flags)))
				break;

			/* If there are no packets in the buffer pool	*/
			/* do not execute dequeue function.				*/
			if (((int) oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) > 0) &&
				(!DEPARTURES_DONE (mu_sim_info_ptr->finish_flags)))
				{
				/* If the newly enqueued micro-sim packet is the only	*/
				/* packet in the system, service that queue next.		*/
				if ((!qm_info->processor_busy) &&
					/*((int) oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) == 1) &&*/
					(!ARRIVALS_DONE (mu_sim_info_ptr->finish_flags)) && (enqueue_id != OPC_INT_UNDEF))
					{
					dequeue_id = enqueue_id;					
					dequeue_pool_ptr = sel_pool_ptr;
					}
				else
					{
					dequeue_pool_ptr = qm_info->qpool_in_service_ptr;
					dequeue_id = dequeue_pool_ptr->queue_to_service;					
					}

				if (MU_SIM_TRACE_ACTIVE (qm_info->interface_index))
					op_prg_odb_print_major ("---------- SYSTEM UPDATE ON DEQUEUE ----------", OPC_NIL);
				
				/* Dequeue next packet from the system */
				Oms_Qm_Packet_Dequeue (&dequeue_pool_ptr, &dequeue_id, OPC_NIL, OPC_NIL);					
				}
			
			if (ARRIVALS_DONE (mu_sim_info_ptr->finish_flags) && !DEPARTURES_DONE (mu_sim_info_ptr->finish_flags) &&
				oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) == 0)
				{
				/* If all arrivals are done and there are no more packets 	*/
				/* to be serviced, it is implied that departures are done.	*/
				/* This situation is encountered in two cases:				*/
				/*	1. When the last packet is in service (or)				*/
				/*  2. When all packet sizes are greater than buffer size.	*/
				mu_sim_info_ptr->finish_flags = SET_DEPARTURES_DONE (mu_sim_info_ptr->finish_flags);
				}
			}
		
		/* Transfer statistics from time-sorted list to stathandles */
		oms_qm_statistics_transfer (qm_info); 
		
		if (MU_SIM_TRACE_ACTIVE (qm_info->interface_index))
			op_prg_odb_print_major ("Exiting SUE", OPC_NIL);

		if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
			fprintf (mu_sim_info_ptr->cvg_fptr, "\nEnd of micro-simulation\n");	
		
		if ((oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) > 0) ||
			(qm_info->prev_pkt_departure_time > current_time))
			{
			/* If there are residual packets in the queue or*/
			/* if last packet in micro-sim will complete 	*/
			/* service after current simulation time, we 	*/
			/* need to emulate the queue being in service.	*/
			/* Otherwise the incoming real packet will be 	*/
			/* serviced without any wait time.				*/
			qm_info->processor_busy = OPC_TRUE;
		
			/* Schedule an interrupt at an appropriate time */
			intrpt_time = current_time;
			
			if (qm_info->prev_pkt_departure_time > current_time)
				{
				intrpt_time = qm_info->prev_pkt_departure_time;				
				}

			/* The intrpt_time will be current_time typica-	*/
			/* -lly after forwardfill as mu-sim packets are	*/
			/* queued up but not in service.				*/
			
			/* Schedule an interrupt only if micro-sim  	*/
			/* pakcets are to be serviced 					*/
			if ((pkptr!= OPC_NIL) &&
				!op_ev_valid (qm_info->dequeue_evhandle))
				{
				(OMS_PKT_DEQUEUE_SCHEDULE(qm_info->arch_type)) (pkptr, 
					qm_info->qpool_in_service_ptr, intrpt_time);
				}
			}
		
		if ((qm_info->processor_busy) &&
			(oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) == 0) &&
			(qm_info->prev_pkt_departure_time <= current_time))			
			{
			/* If the last packet enqueued during micro-sim	*/			
			/* has been serviced, but flags are not reset.	*/
			qm_info->processor_busy = OPC_FALSE;
			}
		}

	/* Reset the retro-mode flag as we will resume  */
	/* the real-time simulation mode.				*/
	mu_sim_info_ptr->called_by_sue = OPC_FALSE;			

	if (!((oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) > 0) ||
			(qm_info->prev_pkt_departure_time >= current_time)))
		{	
		/* Reset the original pool being serviced */
		/* only if there is no residual work from  */
		/* micro_sim.							   */	
		qm_info->qpool_in_service_ptr = pool_in_service_ptr;
		}
			
	if (q_info_ptr->bgutil_active && (pkptr!= OPC_NIL) && !processed_tracer_packet &&
		op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX)) 
		{
		/* Update bgutil table with latest information in tracer packet.	*/
		/* This update information will be used in a subsequent microsim	*/
		oms_bgutil_new_tracer_info_update (
			q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr, 
			pkptr, current_time, qm_info->service_rate,	OPC_NIL, 
			OPC_NIL, OPC_NIL, OmsC_Bgutil_Get_Cur, OPC_NIL);

		if (oms_bgutil_flow_mixing_mode_get (qm_info->arch_type) == OmsC_Bgutil_Mixing_Full) 
			{
			oms_bgutil_pkt_arrivals_store (q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr, 
				OPC_NIL, current_time, 2.0 * current_time, OmsC_Bgutil_New_Tracer_All_Flows);

			oms_micro_sim_next_pkt_arrv_time_compute (qm_info,
				q_info_ptr, current_time, OPC_NIL, "Previous", enqueue_q_id);			
			}			
		}	
		
	FOUT;
	}

static void
oms_qm_mu_sim_perform_from_deq (OmsT_Qm_Info* qm_info, double current_time)	
	{
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool*		qpool_ptr = OPC_NIL;
	
	/** Function to perform micro-simulation after a	**/
	/** packet completes service in a dequeue procedure.**/
	/** This micro-simulation should only update the 	**/
	/** system with possible packet arrivals during the	**/
	/** packet service interval.						**/	
	FIN (oms_qm_mu_sim_perform_from_deq (qm_info));

	mu_sim_info_ptr = qm_info->mu_sim_info_ptr;
	
	if (mu_sim_info_ptr == OPC_NIL)
		FOUT;
	
	if (!mu_sim_info_ptr->called_by_sue)
		{
		/* Align the tick and clock to current_time */
		mu_sim_info_ptr->q_tick = mu_sim_info_ptr->q_clock_time	= current_time;
		
		/* While in real-time operation, invoking the system*/
		/* update engine with both clocks aligned will 		*/
		/* ensure all queues to get backfilled if there were*/
		/* arrivals while previous packet was being serviced*/		
		}
	
	/* Check if there is atleast one background */
	/* traffic flow through this interface.		*/
	if (qm_info->iface_bgutil_active)
		{
		/* Update the queue states with background traffic packet */
		/* arrivals while previous packet was being serviced.	  */
		oms_micro_sim_system_update (qm_info, &qpool_ptr, BACKFILL_DURING_SERVICE);	
		
	
		if (!mu_sim_info_ptr->called_by_sue)
			{
			/* If not in SUE, statistics stored during backfill 	*/
			/* should be transfered. If in SUE, statistics stored 	*/
			/* will be transferred while exiting SUE.				*/
			oms_qm_statistics_transfer (qm_info);
			}
		}
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_Packet_Dequeue (OmsT_Qm_Queue_Pool** qpool_pptr, int* q_id_ptr,
	double* svc_compl_t_ptr, double* deq_t_ptr)
	{
	int 		sel_queue_id;
	double		current_time;
	Packet*		pkptr = OPC_NIL;
	int			prev_q_id;
	Boolean		can_dequeue_pkt = OPC_FALSE;
	
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	OmsT_Qm_Info* 			qm_info = OPC_NIL;
	OmsT_Qm_Queue_Info*		sel_qinfo_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool		*sel_qpool_ptr = OPC_NIL, *prev_qpool_ptr = OPC_NIL;
	
	/* Function invoked to dequeue a packet. It is responsible for	*/
	/* selecting a queue from which the packet has to be dequeued.	*/
	/* It also updates queuing scheme specific run-time variables.	*/
	FIN (Oms_Qm_Packet_Dequeue (qpool_pptr, q_id_ptr, svc_comp_t_ptr, deq_t_ptr));
	
	/* Store the current simulation time into a local variable.		*/
	current_time = op_sim_time ();
	
	/* Dereference some pointers for quick reference */
	prev_qpool_ptr	= *qpool_pptr;
	prev_q_id		= *q_id_ptr;	
	qm_info 		= prev_qpool_ptr->qmgmt_info_ptr;
	mu_sim_info_ptr = qm_info->mu_sim_info_ptr;
		
	if (mu_sim_info_ptr != OPC_NIL)
		{
		/* Perform micro-simulation for the time spent  */
		/* servicing previous packet.					*/
		oms_qm_mu_sim_perform_from_deq (qm_info, current_time); 

		/* Stop all operations if queue sizes have converged */
		if ((mu_sim_info_ptr->called_by_sue) && (Q_SIZES_CONVERGED (mu_sim_info_ptr->cnvg_flags))) 
			FOUT;
		}
	
	/* Update variables on dequeue completion of previous packet */
	if (OMS_PKT_DEQ_COMPLETE_FUNC (prev_qpool_ptr->queue_processing_scheme) != OPC_NIL)
		(OMS_PKT_DEQ_COMPLETE_FUNC (prev_qpool_ptr->queue_processing_scheme))
			(qm_info, prev_qpool_ptr, prev_q_id);
	
	if (oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle) > 0)
		{
		/* Select the queue to service depending on the	*/
		/* the queuing processing mechanism.			*/	
		sel_queue_id = oms_qm_queue_select (qm_info, 
			qm_info->child_queue_pool_ptr, &sel_qpool_ptr);		

		/* Sanity check */
		if (sel_queue_id == OMSC_UNASSIGNED)
			oms_qm_error ("Queue selector could not find a valid queue to service", OPC_NIL);

		/* Some queuing schemes need to set pool-wide parameters 	*/
		/* while performing context-switch between pools.			*/
		if (prev_qpool_ptr != sel_qpool_ptr)
			oms_qm_pool_transition (prev_qpool_ptr, sel_qpool_ptr);
		
		/* Re-reference the queue info array */
		sel_qinfo_ptr = sel_qpool_ptr->queue_info_parray[sel_queue_id];
		
		/* Perform Dequeue test - if a packet can be dequeued now  */
		can_dequeue_pkt = (OMS_DEQ_TEST_FUNC (qm_info->arch_type)) (sel_qinfo_ptr);

		/* In ATM, a BRM/FRM packet might be sent instead of data packet */
		if (can_dequeue_pkt)
			{
			/* Extract packet and update statistics */
			pkptr = oms_qm_packet_extract_handler (qm_info, 
				sel_qinfo_ptr, sel_queue_id, svc_compl_t_ptr, deq_t_ptr);
			
			/* If the following flags were set in previous 	*/
			/*  function call, exit out of the function.	*/
			if ((mu_sim_info_ptr != OPC_NIL) && 
				(mu_sim_info_ptr->called_by_sue && Q_SIZES_CONVERGED (mu_sim_info_ptr->cnvg_flags)))
				{
				FOUT;
				}

			/* Mark the processor of the interface as busy now	*/
			qm_info->processor_busy = OPC_TRUE;
		
			/* If micro-packet was dequeued, this will be OPC_NIL */
			qm_info->sending_packet_ptr = pkptr;

			/* Return the slected the queue and pool */
			*qpool_pptr = sel_qpool_ptr;
			*q_id_ptr	= sel_queue_id;
			
			}
		else
			{
			/* Indicate to OMS_QM client	*/
			/* that dequeue was aborted 	*/
			qm_info->signal = OmsC_Qm_Dequeue_Abort;
			}
		}
	else
		{

		char	qm_trace [64];
		
		/* All queues are empty.		*/
		/* Mark the processor as idle.	*/
		qm_info->processor_busy = OPC_FALSE;
		qm_info->sending_packet_ptr = OPC_NIL;
		qm_info->qpool_in_service_ptr = OPC_NIL;
		qm_info->signal = OmsC_Qm_Dequeue_Abort;

#ifndef	OPD_NO_DEBUG
		sprintf (qm_trace, "oms_qm_%d", qm_info->interface_index);
		if (LTRACE_QM || op_prg_odb_ltrace_active (qm_trace))
			op_prg_odb_print_major ("No packets in the system", OPC_NIL);
		if (LTRACE_WRR (qm_info->interface_index))
			op_prg_odb_print_major ("Resetting all weights and counters", OPC_NIL);
#endif
		
		/* Initialize pool-wide, pool-local and queue-local variables */
		oms_qm_initialize_all_pools (qm_info->child_queue_pool_ptr, current_time);
		
		/* Indicate to the invoker with a flag */
		if (mu_sim_info_ptr != OPC_NIL)
			mu_sim_info_ptr->finish_flags = SET_DEPARTURES_DONE (mu_sim_info_ptr->finish_flags);
		}
	
	FOUT;		
	}

static void
oms_qm_pool_transition (OmsT_Qm_Queue_Pool* prev_qpool_ptr, 
	OmsT_Qm_Queue_Pool* PRG_ARG_UNUSED (cur_qpool_ptr))
	{
	/* Some queuing schemes need to set pool-wide parameters 	*/
	/* while performing context-switch between pools.			*/	
	FIN (oms_qm_pool_transition (prev_qpool, sel_qpool));
	
	/* WFQ needs to imagine that no queue is in service when 	*/
	/* the scheduler selects a queue from previous pool at a	*/
	/* later time. This is true in WFQ/LLQ setup.				*/
	if (prev_qpool_ptr->queue_processing_scheme == OmsC_Qm_WFQ_Queuing)
		prev_qpool_ptr->queue_to_service = OMSC_NO_QUEUES_IN_SERVICE;
		
	/* However, in CQ/LLQ the queue_to_service should not be	*/
	/* changed on context switch.								*/
	
	FOUT;
	}


OMSC_EXPORT void
oms_qm_qscheme_stub (void)
	{
	FIN (oms_qm_qscheme_stub (void));
	
	FOUT;
	}

OMSC_EXPORT void
oms_qm_arch_stub (void)
	{
	FIN (oms_qm_arch_stub (void));
	
	FOUT;
	}

static int
oms_qm_queue_select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* main_qpool_ptr,
	OmsT_Qm_Queue_Pool** sel_qpool_pptr)
	{
	int		sel_queue_id = -1, sel_pool_id = -1;
	
	OmsT_Qm_Queue_Pool*	ith_pool_ptr = OPC_NIL;
	
	/** Function to perform hierarchical search of pools for a queue **/
	FIN (oms_qm_queue_select (qm_info, main_qpool_ptr, sel_qpool_pptr));
	
	if (main_qpool_ptr->queue_info_parray != OPC_NIL)
		{
		/* if this pool has no sub-pools, search its queues */		
		/* based on its queuing scheme.						*/
		sel_queue_id = (OMS_QUEUE_SELECT_FUNC (main_qpool_ptr->queue_processing_scheme))
			(qm_info, main_qpool_ptr);
		
		/* In a recursive call, if we reach this stage, a	*/
		/* queue should be selected. Sanity check queue_id.	*/
		if (sel_queue_id != OMSC_UNASSIGNED)
			*(sel_qpool_pptr) = main_qpool_ptr;
		}
	else if (main_qpool_ptr->queue_pool_parray != OPC_NIL)
		{
		/* Select a sub-pool based on main pool's queuing scheme */
		sel_pool_id = (OMS_QUEUE_SELECT_FUNC (main_qpool_ptr->queue_processing_scheme))
			(qm_info, main_qpool_ptr);
		
		/* Update the sub pool in service for this pool */
		main_qpool_ptr->queue_to_service = sel_pool_id;
		
		ith_pool_ptr = main_qpool_ptr->queue_pool_parray [sel_pool_id];
		
		/* Select a queue from the sub-pool */
		sel_queue_id = oms_qm_queue_select (qm_info, ith_pool_ptr, sel_qpool_pptr);
		}

	FRET (sel_queue_id);
	}

static int
oms_qm_container_is_empty (OmsT_Qm_Queue_Pool* qpool_ptr, int queue_id)
	{
	int 	num_packets;
	
	/* A pool may contain queue sub-pools or queues as	*/
	/* packet containers. Depending on the type check 	*/
	/* if either of them is empty.						*/
	FIN (oms_qm_container_is_empty (qpool_ptr, queue_id));

	if (qpool_ptr->queue_info_parray != OPC_NIL)
		{
		num_packets = oms_buffer_num_packets_get (
			qpool_ptr->queue_info_parray[queue_id]->buffer_handle);
		}
	else if (qpool_ptr->queue_pool_parray != OPC_NIL)
		{
		num_packets = oms_buffer_pool_num_packets_get (
			qpool_ptr->queue_pool_parray [queue_id]->buffer_pool_handle);
		}
	
	/* Return NOT of num_packets as this function 	*/
	/* returns TRUE if the container is empty.		*/
	FRET (!num_packets);
	}

OMSC_EXPORT int
Oms_Qm_FIFO_Queue_Select (OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info), 
	OmsT_Qm_Queue_Pool* PRG_ARG_UNUSED (qpool_ptr))
	{
	FIN (Oms_Qm_FIFO_Queue_Select (qm_info, qpool_pptr));

	/* FIFO will always dequeue from Queue 0 */
	FRET (0);
	}
	
OMSC_EXPORT void
Oms_Qm_Pq_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* PRG_ARG_UNUSED(qpool_ptr))
	{
	int	                attrib_value_int = 0;
	double              attrib_value_dbl = 0.0;
	OmsT_Qm_PQ_Vars*	pq_vars = OPC_NIL;
	OmsT_Qm_Queue_Pool* parent_pool_ptr = OPC_NIL;

	static Pmohandle	qscheme_vars_pmh = OPC_PMO_INVALID;
	
	/** Create structure to store LLQ state variables **/
	FIN (Oms_Qm_Pq_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr));

	/* Done only for queues */
	if (qinfo_ptr == OPC_NIL)
		FOUT;
	
	/* Obtain reference to parent pool */
	parent_pool_ptr = qinfo_ptr->parent_queue_pool_ptr;
	
	/* Check whether the LLQ rate limiter is used or not. */
	(OMS_ATTRIBUTE_GET_FUNC (parent_pool_ptr->qmgmt_info_ptr->arch_type)) 
			(parent_pool_ptr, OmsC_Qm_LLQ_Rate_Limit, qinfo_ptr->queue_index, &attrib_value_dbl);
	
	if (attrib_value_dbl == OMS_LLQ_RATE_LIMITER_NOT_USED)
		FOUT;
	
	/* Get the Rate Limit of the LLQ stored in the queue weight. */
	(OMS_ATTRIBUTE_GET_FUNC (parent_pool_ptr->qmgmt_info_ptr->arch_type)) 
			(parent_pool_ptr, OmsC_Qm_Weight, qinfo_ptr->queue_index, &attrib_value_dbl);
	
	/* Exit if LLQ rate is not configured. This should happen for all global profiles.*/
	if (attrib_value_dbl <= 0.0)
		FOUT;
		
	/* Define pool memory */
	if (qscheme_vars_pmh == OPC_PMO_INVALID)
		{
		qscheme_vars_pmh = op_prg_pmo_define ("OMS_QM (PQ_Vars)", 
			sizeof (OmsT_Qm_PQ_Vars), 20);
		
		if (qscheme_vars_pmh == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define pool for PQ_Vars", "");
		}

	pq_vars = (OmsT_Qm_PQ_Vars*) op_prg_pmo_alloc (qscheme_vars_pmh);

	if (pq_vars == OPC_NIL)
		oms_qm_error ("Unable to allocate memory for PQ Vars", "");
		
	/* Initialize the update time. */
	pq_vars->last_update_time = 0.0;
		
	/* Get the burst size of the LLQ.	*/
	(OMS_ATTRIBUTE_GET_FUNC (parent_pool_ptr->qmgmt_info_ptr->arch_type)) 
		(parent_pool_ptr, OmsC_Qm_Burst_Size_Bytes, qinfo_ptr->queue_index, &attrib_value_int);
		
	/* Initialize the token bucket. */
	pq_vars->num_tokens = attrib_value_int;
		
	qinfo_ptr->qscheme_vars_ptr = (void *) pq_vars;
	
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_Pq_Vars_Delete (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Queue_Pool* PRG_ARG_UNUSED (qpool_ptr))
	{	
	FIN (Oms_Qm_Pq_Vars_Delete (OmsT_Qm_Queue_Info* qinfo_ptr));

	op_prg_mem_free (qinfo_ptr->qscheme_vars_ptr);
	
	FOUT;
	}

OMSC_EXPORT int
Oms_Qm_Pq_Queue_Select (OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info), 
	OmsT_Qm_Queue_Pool* qpool_ptr)
	{
	int					i,queue_id;
	
	/** This is a model of a Priority Queuing mechanism. The highest priority  **/
    /** queue will be served first by the scheduler followed by the next       **/
    /** highest-priority queue, and so on. This function returns the queue     **/
    /** to be served.                                                          **/
	FIN (Oms_Qm_Next_Pq_Queue_Select (qm_info));

	/* Get the number of queues.*/
	i = qpool_ptr->attributes_ptr->no_queues;

	/* Loop through the priorities from the high priority queue to the low	*/
	/* priority queue until we find a non-empty queue.   					*/
	do
		{
		i --;

		/* Obtain the queue index of the queue with prirority i. */
		queue_id = qpool_ptr->attributes_ptr->priority_mapping[i]; 
		}
	while ((i > 0) && oms_qm_container_is_empty (qpool_ptr, queue_id));
		
	/* Return the queue which has to be served.	*/ 
	FRET (queue_id);
	}


/** (CQF - CQ Specific Functions) **/
OMSC_EXPORT int
Oms_Qm_Cq_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr)
	{
	int			number_of_queues;
	int			data_packets;
	int			allowed_byte_count;
	int         q_in_service; 
	
	/** This a model of a Custom Queuing mechanism.			**/
	/** The function returns the next queue to be served.	**/

	/** Custom queuing works by cycling through the series	**/
	/** of queues in round-robin order and sending the		**/
	/** portion of allocated bandwidth for each queue		**/
	/** before moving to the next queue.					**/

	/** Associated with each output queue is a configurable	**/
	/** count, which specifies how many bytes of data 		**/
	/** should be delivered from the current queue before 	**/
	/** the system moves on to the next queue. When a 		**/
	/** particular queue is being processed, packets are	**/
	/** sent until the number of bytes sent exceeds the 	**/
	/** byte count, or until the queue is empty. 			**/
	FIN (Oms_Qm_Cq_Queue_Select (qm_info, qpool_pptr));

	/* Dereference few variables for faster reference */
	q_in_service = qpool_ptr->queue_to_service;
	
	/* It is possible to reach the following condition, if	*/
	/* the LLQs were served earlier and CQs are visited		*/
	/* for the first time.									*/
	if (q_in_service == OMSC_NO_QUEUES_IN_SERVICE)
		q_in_service = 0;
	
	/* Get the number of queues.	*/
	number_of_queues = qpool_ptr->attributes_ptr->no_queues;
	    		
	
	/* Get the number of packets of the current queue.*/
	data_packets = oms_buffer_num_packets_get (
		qpool_ptr->queue_info_parray[q_in_service]->buffer_handle);
	
	/* Get the byte count of the current queue, configured by the user	*/
	(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Byte_Count, 
		q_in_service, &allowed_byte_count);
	
	/* If the current byte count is less than the allowed byte count	*/
	/* of the previous queue that was serviced, we can send packet 		*/
	/* from the same queue if it is not empty.		 					*/
	if ((qpool_ptr->cq_current_byte_count < allowed_byte_count) &&
		(data_packets != 0))
		{
		/* Return the queue which has to be served.	*/	
		FRET (q_in_service);
		}
   	else
		{	
		/* The byte count is exceeded. Select the next queue in	*/
		/* a round-robin fashion. The queue should not be empty.*/
		do
			{
			if (q_in_service == number_of_queues - 1)
				{
				q_in_service = 0;
				}
			else
				{
				q_in_service ++;
				}
			}		
		while (oms_buffer_is_empty (qpool_ptr->queue_info_parray[q_in_service]->buffer_handle));
		}

	/* Set the current byte count to zero.	*/
	qpool_ptr->cq_current_byte_count = 0;

	/* Return the queue which has to be served.	*/ 
	FRET (q_in_service);
	}

OMSC_EXPORT void
Oms_Qm_Cq_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Queue_Pool* qpool_ptr, Packet* pkptr)
	{
	/* Update CQ specific parameter after packet dequeue 			*/
	
	/* Custom queue has pool-wide qscheme specific variables only	*/
	/* It does not have per-q qscheme specific variables. Given a	*/
	/* queue, update the CQ variables on its pool.					*/
	FIN (Oms_Qm_Cq_Vars_Update_Deq (qpool_ptr));
	
	if (qinfo_ptr != OPC_NIL)
		{
		/* Add current packet size to the byte count */
		qinfo_ptr->parent_queue_pool_ptr->cq_current_byte_count += 
			 (op_pk_total_size_get (pkptr) / 8.0);		
		}
	else if (qpool_ptr != OPC_NIL)
		{
		qpool_ptr->cq_current_byte_count += 
		     (op_pk_total_size_get (pkptr) / 8.0);				
		}
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_Cq_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr)
	{
	/* CQ has only pool-wide variables to initialize */
	FIN (Oms_Qm_Cq_Vars_Init (OmsT_Qm_Queue_Pool* qpool_ptr));

	if (((qinfo_ptr == OPC_NIL) && (qpool_ptr == OPC_NIL)) ||
		((qinfo_ptr != OPC_NIL) && (qpool_ptr != OPC_NIL)))
		oms_qm_error ("CQ variables init cannot be performed",
			"Unable to determine if pools or queues should be initialized");
	
	if (qinfo_ptr != OPC_NIL)
		{
		/* Pool-wide CQ specific variables */
		qinfo_ptr->parent_queue_pool_ptr->cq_current_byte_count = 0;
		}
	else if (qpool_ptr != OPC_NIL)
		{
		/* Configurations with pools operating on	*/
		/* sub-pools with CQ is not supported now. 	*/
		/* If needed, the pool weights should be 	*/
		/* updated in a hierarchical fashion 		*/
		/* starting from the root pool, like WRR.	*/		
		oms_qm_error ("Pool operating on sub-pools with CQ is not supported", OPC_NIL);
		}
	
	FOUT;
	}

/** (WFQF - WFQ Specific Functions) **/	
OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr)
	{
	static Pmohandle	qscheme_vars_pmh = OPC_PMO_INVALID;
	
	FIN (Oms_Qm_Wfq_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr));

	/* Define pool memory */
	if (qscheme_vars_pmh == OPC_PMO_INVALID)
		{
		qscheme_vars_pmh = op_prg_pmo_define ("OMS_QM (WFQ_Vars)", 
			sizeof (OmsT_Qm_WFQ_Vars), 20);
		
		if (qscheme_vars_pmh == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define pool for WFQ_Vars", "");
		}

	if (((qinfo_ptr == OPC_NIL) && (qpool_ptr == OPC_NIL)) ||
		((qinfo_ptr != OPC_NIL) && (qpool_ptr != OPC_NIL)))
		oms_qm_error ("WFQ variables cannot be created",
			"Unable to determine if pools or queues should be created");

	qinfo_ptr->qscheme_vars_ptr = (OmsT_Qm_WFQ_Vars*) op_prg_pmo_alloc (qscheme_vars_pmh);
	
	if (qinfo_ptr->qscheme_vars_ptr == OPC_NIL)
		oms_qm_error ("Unable to allocate memory for WFQ Vars", "");
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Delete (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Queue_Pool* PRG_ARG_UNUSED (qpool_ptr))
	{	
	FIN (Oms_Qm_Wfq_Vars_Delete (OmsT_Qm_Queue_Info* qinfo_ptr));

	op_prg_mem_free ((OmsT_Qm_WFQ_Vars*) qinfo_ptr->qscheme_vars_ptr);
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_Wfq_Pkt_Deq_Complete (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, int q_id)
	{
	OmsT_Qm_WFQ_Vars* 	wfq_vars_ptr = OPC_NIL;
	double				current_time = -1.0;
	double				attrib_value_dbl = -1.0;
#ifndef	OPD_NO_DEBUG
	char				msg1 [256], msg2 [256], msg3 [256];
#endif
	
	/** Function invoked on service completion of a packet **/
	FIN (Oms_Qm_Wfq_Pkt_Deq_Complete (qm_info, qpool_ptr, q_id));

	if (qpool_ptr->queue_to_service != OMSC_QUEUE_DELETED)
		{
		wfq_vars_ptr 	= (OmsT_Qm_WFQ_Vars*) qpool_ptr->queue_info_parray [qpool_ptr->queue_to_service]->qscheme_vars_ptr;
		current_time	= op_sim_time ();

		/* Update virtual time. This function is invoked on service	*/
		/* completion of a packet. So virtual time is equal to	the	*/
		/* finish time computed for this packet, while extracted.   */
		if (wfq_vars_ptr->previous_finish_time > qpool_ptr->last_virtual_time)
			qpool_ptr->last_virtual_time = wfq_vars_ptr->previous_finish_time;

#ifndef	OPD_NO_DEBUG
		if (op_prg_odb_ltrace_active ("wfq"))
			{
			sprintf (msg1, "Packet Dequeue Complete from queue [%d]", qpool_ptr->queue_to_service);
			sprintf (msg2, "Virtual Time = [%f]", qpool_ptr->last_virtual_time);
			if (qpool_ptr->queue_to_service != q_id)
				{
				sprintf (msg3, "NOTE: The index of this queue was %d when the service started for this packet.", q_id);
				op_prg_odb_print_major (msg1, msg3, msg2, OPC_NIL);
				}
			else
				op_prg_odb_print_major (msg1, msg2, OPC_NIL);
			}
#endif
		
		/* Update the event time which is end-of-service */
		/*  time for a packet extracted earlier.		 */
		if (qm_info->mu_sim_info_ptr != OPC_NIL && qm_info->mu_sim_info_ptr->called_by_sue)
			{
			if (qpool_ptr->last_real_time < qm_info->prev_pkt_departure_time)
				{
				/* While in micro-sim, previous packet departure	*/
				/* time holds packet end-of-service time.			*/
				qpool_ptr->last_real_time = current_time = qm_info->prev_pkt_departure_time;
				}
			else
				{
				/* do not change last real time. This will occur if */
				/* this is the first packet to depart the system in	*/
				/* micro-simulation.								*/
				current_time = qpool_ptr->last_real_time;
				}
			}
		else
			{
			/* Update the event time */
			qpool_ptr->last_real_time = current_time;
			}
			
		/* Reduce the active weight only if there are no more 	*/
		/* packets left in this queue.	A queue is considered   */
		/* active even when a packet is being serviced but  	*/
		/* does not reside in the queue.						*/
		if (oms_buffer_is_empty (qpool_ptr->queue_info_parray [qpool_ptr->queue_to_service]->buffer_handle))
			{
			(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
				qpool_ptr->queue_to_service, &attrib_value_dbl);
			
			qpool_ptr->total_active_weight -= attrib_value_dbl;
			
#ifndef	OPD_NO_DEBUG
			if (op_prg_odb_ltrace_active ("wfq") || op_prg_odb_ltrace_active ("wfq_wt_change"))
				{
				sprintf (msg1, "Total active weight update to [%d]", qpool_ptr->total_active_weight);
				sprintf (msg2, "Queue ID [%d] is empty", qpool_ptr->queue_to_service);				
				op_prg_odb_print_major (msg1, msg2, OPC_NIL);
				}
#endif			
			}
		}
	
	FOUT;
	}

OMSC_EXPORT int
Oms_Qm_Wfq_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr)
	{
	int			queue_id, minimum_finish_time_queue_index = -1;
	double		minimum_finish_time = -1.0;
	double		num_packets;
	int         next_queue; 
	
	OmsT_Qm_Queue_Info*	qinfo_ptr = OPC_NIL;
	OmsT_Qm_WFQ_Vars*	wfq_vars_ptr = OPC_NIL;
	
	/** This function returns the index of the queue to be served   **/
	/** next by the scheduler.If a low latency queue is present in  **/  
	/** the system it gets absolute priority over the other queues. **/
	/** If there is no low latency queue or the queue is empty the  **/
	/** next queue to be serviced is determined based on virtual    **/
	/** finish times. The finish times are calculated by the means  **/
	/** of the WFQ equation. The queue whose head packet has the    **/
	/** lowest finish time will be served first by the scheduler.	**/
	FIN (Oms_Qm_Next_Wfq_Queue_Select (wfq_info));
	

	/* Find out the minimum finish time among all non-empty subqueues.	*/
	for (queue_id = 0; 
		 queue_id < qpool_ptr->attributes_ptr->no_queues; queue_id ++)
		{	
		qinfo_ptr 		= qpool_ptr->queue_info_parray[queue_id];
		wfq_vars_ptr	= (OmsT_Qm_WFQ_Vars*) qinfo_ptr->qscheme_vars_ptr;
			
		/* If the subqueue is not empty we compare its head packet			*/
		/* to the current minimum finish time. If its head packet finish	*/
		/* time is lowest it becomes the current minimum finish time.		*/
		num_packets = oms_buffer_num_packets_get (qinfo_ptr->buffer_handle);
			
		if (num_packets	> 0.0)
			{
			/* Check if the finish time has not been already been calculated	*/
			/* for this queue. Otherwise compute it again.						*/
			if (wfq_vars_ptr->finish_time == OMSC_UNCOMPUTED)
				{
				wfq_vars_ptr->finish_time = 
					oms_qm_finish_time_compute (queue_id, qm_info, qpool_ptr);
				}
				
			/* Compare the finish time of the other packets and take the	*/
			/* smallest one among all of them.								*/	
			if ((minimum_finish_time == -1.0) ||
				(wfq_vars_ptr->finish_time < minimum_finish_time))
				{
				minimum_finish_time = wfq_vars_ptr->finish_time;
				minimum_finish_time_queue_index = queue_id;
				}
			}
		}
		
	/* The next queue to be serviced is the one with the minimum finish time. */
	next_queue = minimum_finish_time_queue_index; 
		
	/* Return the queue to be serviced.	*/ 
	FRET (next_queue);
	}

OMSC_EXPORT void
oms_qm_wfq_virtual_clock_adjust_on_enq (Packet* pkptr, OmsT_Qm_Info* qm_info,
	OmsT_Qm_Queue_Pool* qpool_ptr, int enq_id)
	{
	double		current_time;
	Ici*		qos_ici_ptr = OPC_NIL;
	double		attrib_value_dbl;
#ifndef	OPD_NO_DEBUG
	char		msg1 [256], msg2 [256], msg3 [256];
#endif
	
	/* Update WFQ specific variables on a packet enqueue */
	FIN (oms_qm_wfq_virtual_clock_adjust_on_enq (pkptr, qm_info, qpool_ptr, enq_id));
	
	/* Store the current simulation time into a local variable.	*/
	current_time = op_sim_time ();
	
	if (qm_info->signal != OmsC_Qm_Queued_Packet)
		{
		/* Packet Dropped. Skip this function */
		FOUT;
		}
	
	if (qm_info->processor_busy)
		{				
		/* The virtual arrival time is inserted in the ICI	*/
		if (!qpool_ptr->total_active_weight == 0)
		   	qpool_ptr->last_virtual_time +=	((current_time - qpool_ptr->last_real_time) *
				qpool_ptr->total_weight) / qpool_ptr->total_active_weight ;

#ifndef	OPD_NO_DEBUG
		if (op_prg_odb_ltrace_active ("wfq"))
			{
			(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
				enq_id, &attrib_value_dbl);
			
			sprintf  (msg1, "Packet Enqueue in Queue [%d] with Weight [%f] and Size [%d]",
				enq_id, attrib_value_dbl, Oms_Qm_Queue_Size_Get (enq_id, qpool_ptr));
			sprintf (msg2, "Virtual time = [%f]", qpool_ptr->last_virtual_time);
			sprintf (msg3, "Total active weight = [%d], Total weight = [%f]",
				qpool_ptr->total_active_weight, qpool_ptr->total_weight);
			op_prg_odb_print_major ("BUSY PROC", msg1, msg2, msg3, OPC_NIL);
			}
#endif			
		
		/* Set this virtual time in the ICI */
		qos_ici_ptr = op_pk_ici_get (pkptr);
		op_ici_attr_set (qos_ici_ptr, "virtual_arrival_time", qpool_ptr->last_virtual_time);
		
		/* Update the sum of the weights of all active queues.	*/
		if ((Oms_Qm_Queue_Size_Get (enq_id, qpool_ptr) == 1) && 
			(enq_id != qpool_ptr->queue_to_service)) 
			{
			(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
				enq_id, &attrib_value_dbl);

			qpool_ptr->total_active_weight += attrib_value_dbl;

#ifndef	OPD_NO_DEBUG
			if (op_prg_odb_ltrace_active ("wfq") || op_prg_odb_ltrace_active ("wfq_wt_change"))
				{
				sprintf (msg1, "Total active weight update to [%d]", qpool_ptr->total_active_weight);
				sprintf (msg2, "First packet enqueue to Queue [%d]", enq_id);
				
				op_prg_odb_print_major (msg1, msg2, OPC_NIL);
				}
#endif			
			}
		
		/* Update the event occurence time */
	    qpool_ptr->last_real_time = current_time;				
		}
	else 
		{
		qos_ici_ptr = op_pk_ici_get (pkptr);
		op_ici_attr_set (qos_ici_ptr, "virtual_arrival_time", 0.0);

		/* Initialize total active weight and finish times of all queues 	*/
		/* if they have not been after the interface has become idle.		*/
		if (qpool_ptr->total_active_weight != 0.0)
			oms_qm_initialize_all_pools (qpool_ptr, current_time);			
	
#ifndef	OPD_NO_DEBUG
		if (op_prg_odb_ltrace_active ("wfq"))
			{
			(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
				enq_id, &attrib_value_dbl);
			
			sprintf  (msg1, "Packet Enqueue in Queue [%d] with Weight [%f] and Size [%d]",
				enq_id, attrib_value_dbl, Oms_Qm_Queue_Size_Get (enq_id, qpool_ptr));
			sprintf (msg2, "Virtual time = [%f]", qpool_ptr->last_virtual_time);
			sprintf (msg3, "Total active weight = [%d], Total weight = [%f]",
				qpool_ptr->total_active_weight, qpool_ptr->total_weight);
			op_prg_odb_print_major ("IDLE PROC", msg1, msg2, msg3, OPC_NIL);			
			}
#endif
		
		/* Obtain the user configured value of weight for the queue */
		(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
			enq_id, &attrib_value_dbl);
		
		/* Adjust the total active weight */
		qpool_ptr->total_active_weight += attrib_value_dbl;
		
#ifndef	OPD_NO_DEBUG
		if (op_prg_odb_ltrace_active ("wfq") || op_prg_odb_ltrace_active ("wfq_wt_change"))
			{
			sprintf (msg1, "Total active weight update to [%d]", qpool_ptr->total_active_weight);
			sprintf (msg2, "First packet enqueue to Queue [%d]", enq_id);			
			op_prg_odb_print_major (msg1, msg2, OPC_NIL);
			}
#endif
		
		/* Update the event occurence time */
	    qpool_ptr->last_real_time = current_time;	
		}
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Queue_Pool* qpool_ptr, Packet* PRG_ARG_UNUSED (pkptr))
	{
	OmsT_Qm_WFQ_Vars*	wfq_vars_ptr = OPC_NIL;
	
	/** Update few WFQ specific parameters on a packet dequeue	*/
	/** Only queue-local and pool-local variables are updated 	*/
	/** in this function. pool-wide variables are updated on 	*/
	/** the completion of packet service.						*/
	FIN (Oms_Qm_Wfq_Vars_Update_Deq (OmsT_Qm_Queue_Pool* qpool_ptr));
	
	if (qinfo_ptr != OPC_NIL)
		{
		wfq_vars_ptr = (OmsT_Qm_WFQ_Vars*) qinfo_ptr->qscheme_vars_ptr;
	
		/* Cache the finish time computed for this packet and reset it */
		wfq_vars_ptr->previous_finish_time = wfq_vars_ptr->finish_time;
		wfq_vars_ptr->finish_time = OMSC_UNCOMPUTED;
		}
	else if (qpool_ptr != OPC_NIL)
		{
		wfq_vars_ptr = (OmsT_Qm_WFQ_Vars*) qpool_ptr->qscheme_vars_ptr;
	
		/* Cache the finish time computed for this packet and reset it */
		wfq_vars_ptr->previous_finish_time = wfq_vars_ptr->finish_time;
		wfq_vars_ptr->finish_time = OMSC_UNCOMPUTED;
		}
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr)
	{
	double	attrib_value_dbl = 0.0;
	OmsT_Qm_WFQ_Vars*	wfq_vars = OPC_NIL;
	OmsT_Qm_Queue_Pool* parent_pool_ptr = OPC_NIL;
	
	/** Initialize WFQ specific variables. WFQ variables	**/
	/** are maintained as queue-local and pool-wide.		**/	
	FIN (Oms_Qm_Wfq_Vars_Init (qinfo_ptr, qpool_ptr));
	
	if (((qinfo_ptr == OPC_NIL) && (qpool_ptr == OPC_NIL)) ||
		((qinfo_ptr != OPC_NIL) && (qpool_ptr != OPC_NIL)))
		oms_qm_error ("CQ variables init cannot be performed", 
			"Unable to determine if pools or queues should be initialized");
	
	/* Initializing queue of a pool */
	if (qinfo_ptr != OPC_NIL)
		{
		/* Obtain reference to parent pool */
		parent_pool_ptr = qinfo_ptr->parent_queue_pool_ptr;

		/* Initialize queue-local variables */
		wfq_vars = (OmsT_Qm_WFQ_Vars*) qinfo_ptr->qscheme_vars_ptr;		
		wfq_vars->previous_finish_time = 0.0;
		wfq_vars->finish_time = OMSC_UNCOMPUTED;
		
		/* Get the weight of the queue.	*/
		(OMS_ATTRIBUTE_GET_FUNC (parent_pool_ptr->qmgmt_info_ptr->arch_type)) 
			(parent_pool_ptr, OmsC_Qm_Weight, qinfo_ptr->queue_index, &attrib_value_dbl);
		
		/* Update the parent pool's pool-wide vars */
		parent_pool_ptr->total_weight  += attrib_value_dbl;
		}
	else if (qpool_ptr != OPC_NIL)
		{
		/* Configurations with pools operating on sub-pools */
		/* with WFQ is not supported now. If needed, the	*/	
		/* pool weights should be updated in a hierarchical	*/
		/* fashion starting from the root pool, like WRR.	*/
		oms_qm_error ("Pools operating on sub-pools with WFQ is not supported", OPC_NIL);
		}
	
	FOUT;
	}

/* RR specific functions */
OMSC_EXPORT int
Oms_Qm_RR_Queue_Select (OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info_ptr), 
	OmsT_Qm_Queue_Pool *pool_ptr)
	{	
	int               curr_index         = OMSC_UNASSIGNED;
	int               next_index         = OMSC_UNASSIGNED; 
	int               starting_index     = OMSC_UNASSIGNED; 

	/** This function returns the next queue index or the   **/
	/** subpool index to be serviced in the RR fashion      **/
	FIN (Oms_Qm_RR_Queue_Select (<args>));
	
	/* Get the index of the currently serviced queue or pool */
	curr_index = pool_ptr->queue_to_service;
		
	if (curr_index < 0)
		next_index = -1;
	else
		next_index = curr_index;

	/* Get the next pool/queue index                         */
	next_index++;
	
	if (next_index >= pool_ptr->attributes_ptr->no_queues)
		next_index = 0;		
	
	/* Set the starting index so that we do not get in a loop */
	starting_index = next_index;
	
	while (OPC_TRUE)
		{
		/* Keep looking for next pool/queue until	*/
		/* we find a non-empty one.					*/
		
		/* Check to see if the container has pkts   */
		if (!oms_qm_container_is_empty (pool_ptr, next_index))
			break;
		
		/* Get the next pool/queue index            */
		next_index++;
		
		if (next_index >= pool_ptr->attributes_ptr->no_queues)
			next_index = 0;		
		
		/* Check to see if we have covered all the  */
		/* containers within this pool              */
		if (next_index == starting_index)
			oms_qm_error ("The pool does not contain any container which has packets", ""); 
		}
	
	FRET (next_index);
	}

/* WRR specific functions */
OMSC_EXPORT void
Oms_Qm_WRR_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr)
	{
	static Pmohandle	qscheme_wrr_vars_pmh = OPC_PMO_INVALID;
	OmsT_Qm_WRR_Vars*   wrr_ptr;

	/** This function creates the qscheme specific variables for the **/
	/** given pool or the queue.                                     **/
	FIN (Oms_Qm_WRR_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, pool_ptr));

	/* Define pool memory */
	if (qscheme_wrr_vars_pmh == OPC_PMO_INVALID)
		{
		qscheme_wrr_vars_pmh = op_prg_pmo_define ("OMS_QM (WRR_Vars)", 
			sizeof (OmsT_Qm_WRR_Vars), 20);
		
		if (qscheme_wrr_vars_pmh == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define pool for WRR_Vars", "");
		}
	
	/* Allocate memory for the qscheme specific variables             */
	wrr_ptr = (OmsT_Qm_WRR_Vars*) op_prg_pmo_alloc (qscheme_wrr_vars_pmh);
	
	if (wrr_ptr == OPC_NIL)
		oms_qm_error ("Unable to allocate memory for WRR Vars", "");

	/* Intialize its members */
	wrr_ptr->queue_weight 	= 0.0;
	wrr_ptr->queue_counter 	= 0.0;
	
	/* Associate it with either the pool or the queue as requested    */
	if (qinfo_ptr != OPC_NIL && pool_ptr == OPC_NIL)
		qinfo_ptr->qscheme_vars_ptr = wrr_ptr;	

	else if (qinfo_ptr == OPC_NIL && pool_ptr != OPC_NIL)
		pool_ptr->qscheme_vars_ptr = wrr_ptr;
	else
		oms_qm_error ("Cannot create qscheme vars for both pool and queue simultaneously", "");
	
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_WRR_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr)
	{
	double                  attrib_value_dbl   = 0.0;
	OmsT_Qm_WRR_Vars*       wrr_ptr            = OPC_NIL;
	
	/** Initialize WRR variables for a given queue or the pool **/
	FIN (Oms_Qm_WRR_Vars_Init (qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr));

	/* --------------------------------------------------------	*/
	/* WRR maintains all queue-local, pool-local and pool-wide	*/
	/* variables in a per-vc with per-class scenario.			*/
	/*															*/
	/* WRR maintains only queue-local and pool-wide variables	*/
	/* in a per-class scenario.									*/
	/* --------------------------------------------------------	*/
	/* Given a queue, update its queue-local variables and its	*/
	/* parent pool's pool-wide variables.						*/
	/*															*/
	/* Given a pool, update its pool-local variables and its 	*/
	/* parent pool's pool-wide variables.						*/
	/* --------------------------------------------------------	*/
	
	if (((qinfo_ptr == OPC_NIL) && (pool_ptr == OPC_NIL)) ||
		((qinfo_ptr != OPC_NIL) && (pool_ptr != OPC_NIL)))
		oms_qm_error ("WRR variables init cannot be performed",
			"Unable to determine if pools or queues should be initialized");

	/* Given a pool, update its pool-local variables  */
	/* and its parent pool's pool-wide variables.	  */	
	if (pool_ptr != OPC_NIL)
		{
		wrr_ptr = (OmsT_Qm_WRR_Vars *) pool_ptr->qscheme_vars_ptr;
		
		/**--- Initialize pool-local WRR variables ---**/
		wrr_ptr->queue_weight   = (OMS_GET_POOL_WEIGHT_FUNC (pool_ptr->qmgmt_info_ptr->arch_type)) (pool_ptr);
		wrr_ptr->queue_counter 	= wrr_ptr->queue_weight;
		
		/**--- Update the parent pool's pool-wide WRR variables ---**/
		pool_ptr->parent_queue_pool_ptr->queue_weight_sum += 
			(double) wrr_ptr->queue_weight;
		
		pool_ptr->parent_queue_pool_ptr->queue_counter_sum  = 
			pool_ptr->parent_queue_pool_ptr->queue_weight_sum;
		}
	else
		{
		/* Given a queue, update its queue-local variables 	*/
		/* and its parent pool's pool-wide variables.		*/
		wrr_ptr = (OmsT_Qm_WRR_Vars *) qinfo_ptr->qscheme_vars_ptr;
		
		/* Get the weight of the queue                          */
		(OMS_ATTRIBUTE_GET_FUNC (qinfo_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->arch_type)) 
			(qinfo_ptr->parent_queue_pool_ptr, OmsC_Qm_Weight, qinfo_ptr->queue_index, &attrib_value_dbl);
		
		/* Update queue-local WRR variables */
		wrr_ptr->queue_weight = (int) attrib_value_dbl;
		wrr_ptr->queue_counter = wrr_ptr->queue_weight;
		
		/* Update the parent pool's pool-wide WRR variables	*/
		qinfo_ptr->parent_queue_pool_ptr->queue_weight_sum += 
			(double) wrr_ptr->queue_weight;
		
		qinfo_ptr->parent_queue_pool_ptr->queue_counter_sum  = 
			qinfo_ptr->parent_queue_pool_ptr->queue_weight_sum;
		}
	
	FOUT;
	}


OMSC_EXPORT int
Oms_Qm_WRR_Queue_Select (OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info_ptr), 
	OmsT_Qm_Queue_Pool *pool_ptr)
	{
	
	int               	curr_index         = OMSC_UNASSIGNED;
	int               	zero_counter_index = OMSC_UNASSIGNED;
	int               	next_index; 
	int               	starting_index; 
	int				  	pool_index;
	Boolean           	index_found        = OPC_FALSE;
	Boolean          	has_pools          = OPC_FALSE;
	OmsT_Qm_WRR_Vars* 	wrr_ptr            = OPC_NIL;
#ifndef	OPD_NO_DEBUG
	char			  	msg1 [256];
#endif
	
	/** This function returns the next queue index or the subpool	**/
	/** index to be serviced in the WRR fashion.     				**/
	FIN (Oms_Qm_WRR_Queue_Select (OmsT_Qm_Info *qm_info_ptr, OmsT_Qm_Queue_Pool *pool_ptr));
	
	/* Get the index of the currently serviced queue or pool.		*/
	curr_index = pool_ptr->queue_to_service;
		
	if (curr_index < 0)
		next_index = -1;
	else
		next_index = curr_index;

	/* Determine if this contains queues or sub pools        		*/
	if (pool_ptr->queue_pool_parray != OPC_NIL)
		has_pools = OPC_TRUE;
	else
		has_pools = OPC_FALSE;

	/* Get the next pool/queue index                        		*/
	next_index++;
	
	if (next_index >= pool_ptr->attributes_ptr->no_queues)
		next_index = 0;		
	
	/* Set the starting index so that we do not get in a loop.		*/
	starting_index = next_index;
	
	while (!index_found)
		{
		/* Keep looking for next pool/queue until we find a			*/
		/* non-empty one.											*/
		
		/* Get the pointer to the pool/queue qscheme vars.			*/
		if (has_pools)
			wrr_ptr = (OmsT_Qm_WRR_Vars *) (pool_ptr->queue_pool_parray [next_index])->qscheme_vars_ptr;
		else
			wrr_ptr = (OmsT_Qm_WRR_Vars *) (pool_ptr->queue_info_parray [next_index])->qscheme_vars_ptr;
		
		/* Check to see if the container has pkts   				*/
		if (!oms_qm_container_is_empty (pool_ptr, next_index))
			{
			/* Check to see if the counter is pos.  				*/
			if (wrr_ptr->queue_counter > 0)
				index_found = OPC_TRUE;
			else
				zero_counter_index = next_index;
			}
		
		if (index_found)
			{
			FRET (next_index);
			}
		
		/* Get the next pool/queue index.            				*/
		next_index++;
		
		if (next_index >= pool_ptr->attributes_ptr->no_queues)
			next_index = 0;		
		
		/* Check to see if we have covered all the containers		*/
		/* within this pool.										*/
		if (next_index == starting_index)
			{
			/* See if there is any zero counter container.          */
			if (zero_counter_index != OMSC_UNASSIGNED)
				{
				/* If we reach this point then that means all the	*/
				/* non-empty containers have zero counter. Hence,	*/
				/* it is time to reset the counters for all the		*/
				/* queues. First reset pool's aggregate weight.		*/
				pool_ptr->queue_counter_sum = pool_ptr->queue_weight_sum;
			
				/* Now reset the counters for all queues in the		*/
				/* pool.											*/
				for (pool_index = 0; pool_index < pool_ptr->attributes_ptr->no_queues; pool_index++)
					{
					if (has_pools)
						wrr_ptr = (OmsT_Qm_WRR_Vars *) pool_ptr->queue_pool_parray [pool_index]->qscheme_vars_ptr;				
					else
						wrr_ptr = (OmsT_Qm_WRR_Vars *) pool_ptr->queue_info_parray [pool_index]->qscheme_vars_ptr;
					wrr_ptr->queue_counter = wrr_ptr->queue_weight;
					}

#ifndef	OPD_NO_DEBUG
				/* Write an ODB trace message if enabled.			*/
				if (LTRACE_WRR (pool_ptr->qmgmt_info_ptr->interface_index))
					{
					sprintf (msg1, "parent_counter_sum = [%f]",	pool_ptr->queue_counter_sum);				
					op_prg_odb_print_major ("Resetting counter for parent pool and sub-pools", msg1, OPC_NIL);
					}
#endif
				
				/* Go over the list of the containers again.		*/
				zero_counter_index = OMSC_UNASSIGNED;
				}
			else
				oms_qm_error ("The pool does not contain any container which has packets", ""); 
			}
		}
	
	/* We should not reach this point under any condition.			*/
	FRET (zero_counter_index);
	}


OMSC_EXPORT void
Oms_Qm_WRR_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Queue_Pool* pool_ptr, Packet* PRG_ARG_UNUSED (pkptr))
	{	
	OmsT_Qm_WRR_Vars*          wrr_ptr          = OPC_NIL;
	int                        queue_type       = 0;
	double                     attrib_value_dbl = 0.0;
	int                        q_index = 0, pool_index = 0; 
	OmsT_Qm_Queue_Pool*        parent_pool_ptr  = OPC_NIL;
#ifndef	OPD_NO_DEBUG
	char					   msg1 [256], msg2 [256];
#endif
	
	/** This function updates the WRR variables for the given queue	**/
	/**  or pool. It will be called on a packet dequeue. 			**/
	FIN (Oms_Qm_WRR_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, pool_ptr, pkptr));
	
	if (((qinfo_ptr == OPC_NIL) && (pool_ptr == OPC_NIL)) ||
		((qinfo_ptr != OPC_NIL) && (pool_ptr != OPC_NIL)))
		oms_qm_error ("WRR variables dequeue update cannot be performed",
			"Unable to determine if pools or queues should be initialized");
	
	/* For a given pool, update its pool-local variables */
	/* and its parent pool's pool-wide variables.		 */
	if (pool_ptr != OPC_NIL)
		{
		/* Obtain reference to pool-local variables */
		wrr_ptr = (OmsT_Qm_WRR_Vars *) pool_ptr->qscheme_vars_ptr;
		
        /* Decrease the counter                                 */
		wrr_ptr->queue_counter --;
		
		/* Cache the mother pool pointer                        */
		parent_pool_ptr = pool_ptr->parent_queue_pool_ptr;
		
		/* Decrease the count for the parent pool as well       */
		parent_pool_ptr->queue_counter_sum --;		

#ifndef	OPD_NO_DEBUG
		if (LTRACE_WRR (pool_ptr->qmgmt_info_ptr->interface_index))
			{
			sprintf (msg2, "counter = [%d], parent_counter_sum = [%f]",
				wrr_ptr->queue_counter, parent_pool_ptr->queue_counter_sum);

			if (pool_ptr->attributes_ptr->pool_type == 2)
				strcpy (msg1, "Per VC Pool");
			else 
				strcpy (msg1, "Per Class Pool");
			
			op_prg_odb_print_major ("Decrementing counter for", msg1, msg2, OPC_NIL);
			}
#endif
		
		if (parent_pool_ptr->queue_counter_sum <= 0)
			{
			/* Reset the counter for the parent pool and all    */
			/* the sub pools within it.                         */
			parent_pool_ptr->queue_counter_sum = parent_pool_ptr->queue_weight_sum;
			
			for (pool_index = 0; pool_index < parent_pool_ptr->attributes_ptr->no_queues; pool_index ++)
				{
				wrr_ptr = (OmsT_Qm_WRR_Vars *) 
					parent_pool_ptr->queue_pool_parray [pool_index]->qscheme_vars_ptr;
				
				wrr_ptr->queue_counter = wrr_ptr->queue_weight;
				}

#ifndef	OPD_NO_DEBUG
			if (LTRACE_WRR (pool_ptr->qmgmt_info_ptr->interface_index))
				{
				sprintf (msg1, "parent_counter_sum = [%f]",	parent_pool_ptr->queue_counter_sum);

				op_prg_odb_print_major ("Resetting counter for parent pool and sub-pools", 
					msg1, OPC_NIL);
				}
#endif			
			}
		}
	else
		{
		/* For a given queue, update its queue-local vars	*/
		/* and its parent pool's pool-wide variables.		*/
		
		/* Cache the reference to queue-local variables	*/
		wrr_ptr = (OmsT_Qm_WRR_Vars *) qinfo_ptr->qscheme_vars_ptr;
		
		/* Cache the pointer of the parent of this queue */
		parent_pool_ptr = qinfo_ptr->parent_queue_pool_ptr;

		/* Get the type of the queue. If this is a signaling    */
		/* queue, nothing will be done.                         */
		(OMS_ATTRIBUTE_GET_FUNC (parent_pool_ptr->qmgmt_info_ptr->arch_type)) 
			(parent_pool_ptr, OmsC_Qm_Queue_Type, qinfo_ptr->queue_index, &attrib_value_dbl);
		
		queue_type = (int) attrib_value_dbl;
		
		if (queue_type != OMSC_NON_DATA_QUEUE)
			{
			wrr_ptr->queue_counter --;
			parent_pool_ptr->queue_counter_sum --;
			
#ifndef	OPD_NO_DEBUG
			if (LTRACE_WRR (parent_pool_ptr->qmgmt_info_ptr->interface_index))
				{
				sprintf (msg2, "counter = [%d], parent_counter_sum = [%f]",
					wrr_ptr->queue_counter, parent_pool_ptr->queue_counter_sum);

				if (parent_pool_ptr->attributes_ptr->pool_type == 2)
					sprintf (msg1, "queue [%d] in Per VC Pool", qinfo_ptr->queue_index);
				else 
					sprintf (msg1, "queue [%d] in Per Class Pool", qinfo_ptr->queue_index);
			
				op_prg_odb_print_major ("Decrementing counter for", msg1, msg2, OPC_NIL);
				}
#endif			
			}
		
		/* Check to see if the pool sum counter is zero         */
		if (parent_pool_ptr->queue_counter_sum <= 0)
			{
			/* Reset the counter for the parent pool and all    */
			/* queues within this pool                          */
			parent_pool_ptr->queue_counter_sum = parent_pool_ptr->queue_weight_sum;
			
			for (q_index = 0; q_index < parent_pool_ptr->attributes_ptr->no_queues; q_index ++)
				{
				wrr_ptr = (OmsT_Qm_WRR_Vars *) 
					parent_pool_ptr->queue_info_parray [q_index]->qscheme_vars_ptr;
				
				wrr_ptr->queue_counter = wrr_ptr->queue_weight;				
				}

#ifndef	OPD_NO_DEBUG
			if (LTRACE_WRR (parent_pool_ptr->qmgmt_info_ptr->interface_index))
				{
				sprintf (msg2, "parent_counter_sum = [%f]",	parent_pool_ptr->queue_counter_sum);

				if (parent_pool_ptr->attributes_ptr->pool_type == 2)
					strcpy (msg1, "Per VC Pool");
				else 
					strcpy (msg1, "Per Class Pool");
				
				op_prg_odb_print_major ("Resetting counter for parent pool and its queues", 
					msg1, msg2, OPC_NIL);
				}
#endif			
			}
		}
	
	FOUT;
	}

/* XXRRF: DWRR_MDRR_MWRR specific functions */

OMSC_EXPORT void
Oms_Qm_XXRR_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr)
	{
	static Pmohandle	qscheme_dwrr_mdrr_mwrr_vars_pmh = OPC_PMO_INVALID;
	OmsT_Qm_XXRR_Vars*	dwrr_mdrr_mwrr_ptr = OPC_NIL;

	/** This function creates the qscheme specific variables for the **/
	/** given pool or the queue.                                     **/
	FIN (Oms_Qm_XXRR_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, pool_ptr));

	/* Nothing needs to be done in this case. Since we are calling */
	/* the init/creat func for both the pools & the queues as some */
	/* queuing scheme and architecture might require the pools to  */
	/* have the qscheme variables, this condition will occur. For  */
	/* this scheme this is just a reduntant call.                  */
	if (qinfo_ptr == OPC_NIL && pool_ptr != OPC_NIL)
		FOUT;
	
	/* Define pool memory */
	if (qscheme_dwrr_mdrr_mwrr_vars_pmh == OPC_PMO_INVALID)
		{
		qscheme_dwrr_mdrr_mwrr_vars_pmh = op_prg_pmo_define ("OMS_QM (DWRR_MDRR_MWRR_Vars)", 
			sizeof (OmsT_Qm_XXRR_Vars), 20);
		
		if (qscheme_dwrr_mdrr_mwrr_vars_pmh == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define pool for DWRR_MDRR_MWRR_Vars", "");
		}
	
	/* Allocate memory for the qscheme specific variables             */
	dwrr_mdrr_mwrr_ptr = (OmsT_Qm_XXRR_Vars*) op_prg_pmo_alloc (qscheme_dwrr_mdrr_mwrr_vars_pmh);
	
	if (dwrr_mdrr_mwrr_ptr == OPC_NIL)
		oms_qm_error ("Unable to allocate memory for DWRR_MDRR_MWRR Vars", "");
		
	/* Associate it with the queue as requested                       */
	qinfo_ptr->qscheme_vars_ptr = dwrr_mdrr_mwrr_ptr;	
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Qm_XXRR_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr)
	{
	OmsT_Qm_XXRR_Vars*      dwrr_mdrr_mwrr_ptr = OPC_NIL;
	double					attrib_value_dbl;
	
	/** Initialize DWRR_MDRR_MWRR variables for a given queue **/
	FIN (Oms_Qm_XXRR_Vars_Init (qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr));

	/* Initialize the deficit counter on each queue. XXRR also	*/
	/* uses the pool-wide attribute CQ_CURRENT_BYTE_COUNT.		*/
	if (qinfo_ptr == OPC_NIL && pool_ptr != OPC_NIL)
		FOUT;
	
	if (qinfo_ptr != OPC_NIL)
		{
		(OMS_ATTRIBUTE_GET_FUNC (qinfo_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->arch_type)) 
			(qinfo_ptr->parent_queue_pool_ptr, OmsC_Qm_Weight, qinfo_ptr->queue_index, &attrib_value_dbl);
		
		dwrr_mdrr_mwrr_ptr = (OmsT_Qm_XXRR_Vars *) qinfo_ptr->qscheme_vars_ptr;				
		dwrr_mdrr_mwrr_ptr->deficit_counter = attrib_value_dbl;		
		}
	else if (pool_ptr != OPC_NIL)
		{
		/* Configurations with pools operating on	*/
		/* sub-pools is not supported now. 			*/
		/* If needed, the pool weights should be 	*/
		/* updated in a hierarchical fashion 		*/
		/* starting from the root pool, like WRR.	*/		
		oms_qm_error ("Pool operating on sub-pools with MWRR/MDRR/DWRR is not supported", OPC_NIL);
		}
	
	FOUT;	
	}

OMSC_EXPORT void
Oms_Qm_XXRR_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Queue_Pool* qpool_ptr, Packet* pkptr)
	{
	OmsT_Qm_XXRR_Vars*      xxrr_vars_ptr = OPC_NIL;
	OmsT_Qm_Queuing_Scheme	queuing_scheme;
	OpT_Packet_Size			packet_size_bytes;
	
	/* Updating qscheme specific variables after packet is extracted. 	*/
	/* For XXRR, both queue-local variables are updated.				*/
	FIN (Oms_Qm_XXRR_Vars_Update_Deq (qinfo_ptr, qpool_ptr, pkptr));
	
	if (qinfo_ptr != OPC_NIL)
		{
		packet_size_bytes = (OpT_Packet_Size) (ceil) (op_pk_total_size_get (pkptr) / 8.0);
		
		queuing_scheme = qinfo_ptr->parent_queue_pool_ptr->queue_processing_scheme;
		xxrr_vars_ptr = (OmsT_Qm_XXRR_Vars *) qinfo_ptr->qscheme_vars_ptr;
		
		if (queuing_scheme == OmsC_Qm_MWRR_Queuing)
			{
			/* Update queue-local variables */
			xxrr_vars_ptr->deficit_counter -= (packet_size_bytes / 53);
			}
		else if (queuing_scheme == OmsC_Qm_MDRR_Queuing)
			{
			xxrr_vars_ptr->deficit_counter -= packet_size_bytes;
			}
		else if (queuing_scheme == OmsC_Qm_DWRR_Queuing)
			{
			if (xxrr_vars_ptr->deficit_counter >= packet_size_bytes)
				xxrr_vars_ptr->deficit_counter -= packet_size_bytes;
			}
		}
	else if (qpool_ptr != OPC_NIL)
		{
		/* Configurations with pools operating on	*/
		/* sub-pools is not supported now. 			*/
		/* If needed, the pool weights should be 	*/
		/* updated in a hierarchical fashion 		*/
		/* starting from the root pool, like WRR.	*/		
		oms_qm_error ("Pool operating on sub-pools with MWRR/MDRR/DWRR is not supported", OPC_NIL);
		}
		
	FOUT;
	}

	
OMSC_EXPORT int
Oms_Qm_XXRR_Queue_Select (OmsT_Qm_Info *qm_info, OmsT_Qm_Queue_Pool *qpool_ptr)
	{
	OmsT_Qm_XXRR_Vars* 		xxrr_vars_ptr = OPC_NIL;
	OmsT_Qm_Queue_Info*		qinfo_ptr = OPC_NIL;
	OmsT_Qm_Queuing_Scheme	queuing_scheme;
	
	int		q_in_service;
	int		number_of_queues;
	double	confgd_weight;
	Boolean	ok_to_service = OPC_FALSE;
	Packet*	pkptr;
	OpT_Packet_Size	 packet_size;
	OpT_Packet_Size  packet_size_bytes;
	
	/** This type of queuing scheme does not support hierarchy        **/
	/** This function returns the next queue index to be serviced in  **/
	/** the DWRR or MDRR or MWRR fashion                              **/
	FIN (Oms_Qm_XXRR_Queue_Select (OmsT_Qm_Info *qm_info_ptr, OmsT_Qm_Queue_Pool *pool_ptr));
	
	/* Dereference few variables for faster access */
	q_in_service 	= qpool_ptr->queue_to_service;
	if (q_in_service == OMSC_NO_QUEUES_IN_SERVICE)
		q_in_service = 0;

	qinfo_ptr 		= qpool_ptr->queue_info_parray [q_in_service];
	xxrr_vars_ptr 	= (OmsT_Qm_XXRR_Vars *) qinfo_ptr->qscheme_vars_ptr;
	queuing_scheme  = qpool_ptr->queue_processing_scheme;
	
	
	/* Get the number of queues.	*/
	number_of_queues = qpool_ptr->attributes_ptr->no_queues;
	
	/* Get the weight of the current queue, configured by the user	*/
	(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
		q_in_service, &confgd_weight);
	
	switch (queuing_scheme)
		{
		case OmsC_Qm_MWRR_Queuing:
		case OmsC_Qm_MDRR_Queuing:
			{
			if (xxrr_vars_ptr->deficit_counter > 0)
				ok_to_service = OPC_TRUE;
			break;
			}
			
		case OmsC_Qm_DWRR_Queuing:
			{
			pkptr = (Packet *) oms_buffer_access (qinfo_ptr->buffer_handle, 0, OPC_NIL);
			
			if (pkptr == OPC_NIL)
				ok_to_service = OPC_FALSE;
			else
				{
				packet_size = op_pk_total_size_get (pkptr);
				packet_size_bytes = packet_size / 8;

				if (xxrr_vars_ptr->deficit_counter >= packet_size_bytes)
					ok_to_service = OPC_TRUE;
				}
			
			break;
			}
		default:
			break;	
		}
	
	/* If the current byte count is less than the allowed byte count	*/
	/* of the previous queue that was serviced, we can send packet 		*/
	/* from the same queue if it is not empty.		 					*/
	if (ok_to_service &&
		(!oms_qm_container_is_empty (qpool_ptr, q_in_service)))	
		{
		/* Return the queue which has to be served.	*/	
		FRET (q_in_service);
		}
	else if (oms_qm_container_is_empty (qpool_ptr, q_in_service))	
		{
		xxrr_vars_ptr->deficit_counter 	= confgd_weight;
		}
	
	/* Previous queue serviced has either in deficit or has		*/
	/* no more packets to send. Select the next non-empty		*/
	/* queue which is not in deficit, in a round-robin fashion.	*/
	do
		{
		ok_to_service = OPC_TRUE;
		
		if (q_in_service == number_of_queues - 1)
			{
			q_in_service = 0;
			}
		else
			{
			q_in_service ++;
			}
		
		qinfo_ptr 		= qpool_ptr->queue_info_parray [q_in_service];
		xxrr_vars_ptr 	= (OmsT_Qm_XXRR_Vars *) qinfo_ptr->qscheme_vars_ptr;
		
		switch (queuing_scheme)
			{
			case OmsC_Qm_MWRR_Queuing:
			case OmsC_Qm_MDRR_Queuing:
				{
				if (xxrr_vars_ptr->deficit_counter <= 0)
					{
					/* Get the weight of the current queue, configured by the user	*/
					(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
						q_in_service, &confgd_weight);
			
					xxrr_vars_ptr->deficit_counter += confgd_weight;
			
					if (xxrr_vars_ptr->deficit_counter <= 0)
						ok_to_service = OPC_FALSE;
					}
				
				break;
				}
				
			case OmsC_Qm_DWRR_Queuing:
				{
				pkptr = (Packet *) oms_buffer_access (qinfo_ptr->buffer_handle, 0, OPC_NIL);
				
				if (pkptr == OPC_NIL)
					ok_to_service = OPC_FALSE;
				else
					{
					packet_size = op_pk_total_size_get (pkptr);
					packet_size_bytes = packet_size / 8;
				
					/* Get the weight of the current queue, configured by the user	*/
					(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
						q_in_service, &confgd_weight);
			
					xxrr_vars_ptr->deficit_counter += confgd_weight;
					
					if (xxrr_vars_ptr->deficit_counter <= packet_size_bytes)
						ok_to_service = OPC_FALSE;
					}
				
				break;
				}
			default:
				break;	
			}	
		}		
	while (oms_qm_container_is_empty (qpool_ptr, q_in_service) || (!ok_to_service));

	/* Return the queue which has to be served.	*/ 
	FRET (q_in_service);	
	}


OMSC_EXPORT int
Oms_Qm_Queue_Size_Get (int queue_id, OmsT_Qm_Queue_Pool *qpool_ptr)
	{
	int	q_size;

	/** This function returns the number of packets	**/
	/** in a queue.									**/
	FIN (Oms_Qm_Queue_Size_Get (queue_id, qpool_ptr));

	q_size = oms_buffer_num_packets_get (qpool_ptr->queue_info_parray[queue_id]->buffer_handle);

	FRET (q_size);
	}


OMSC_EXPORT void
Oms_Qm_Average_Queue_Size_Update (OmsT_Qm_Queue_Info* queue_info_ptr, 
	int exp_weight_factor)
	{
	double			avge_queue_size, wq, m, last_start_idle_time;
	int				queue_size;
	double			typical_transmission_time_for_a_small_packet = 0.001;

	/** This function is in charge of updating the average	**/
	/** queue size, which is used by RED to determine if	**/
	/** a packet has to be dropped because of congestion.	**/
	/** This function should be called only when a packet	**/
	/** enters the system.									**/
	/** This function updates the average queue size in the	**/
	/** data structure and returns the average queue size.	**/
	FIN (Oms_Qm_Average_Queue_Size_Update (qm_info, qinfo_ptr, exp_wt_factor));

	/* Get the parameters to compute the average queue size.	*/
	avge_queue_size = ((OmsT_Qm_RED_Vars *) queue_info_ptr->
		drop_policy_vars_ptr)->average_queue_size;
	queue_size = (int) oms_buffer_num_packets_get (queue_info_ptr->buffer_handle);
	wq = pow (0.5, exp_weight_factor);
	last_start_idle_time = ((OmsT_Qm_RED_Vars *) queue_info_ptr->
		drop_policy_vars_ptr)->start_idle_time;

	/* Compute the average queue size.	*/	
	if (queue_size == 0)
		{
		/* Because RED computes the average queue size at packets arrival. rather	*/
		/* than at fixed time intervals, the calculation of the average queue size	*/
		/* is modified when a packet arrives to an empty queue.						*/
		m = (op_sim_time () - last_start_idle_time) / typical_transmission_time_for_a_small_packet;
		avge_queue_size = pow ((1 - wq), m) * avge_queue_size;
		}
	else
		{
		avge_queue_size = (avge_queue_size * (1 - wq)) + (queue_size * wq);		
		}

	/* Update the average queue size in the data structure.	*/
	((OmsT_Qm_RED_Vars *) queue_info_ptr->
		drop_policy_vars_ptr)->average_queue_size = avge_queue_size;

	/* Return the new average queue size.	*/
	FOUT;
	}


OMSC_EXPORT void
oms_qm_statistic_set (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Stat_Index stat_index, OmsT_Dim_Stat_Handle dim_shandle)
	{
	/** Function to set stathandles passed  **/
	/** by the client of the QM package.	**/
	FIN (oms_qm_statistic_set (qinfo_ptr, stat_index, shandle_ptr));
	
	if (qinfo_ptr == OPC_NIL)
		FOUT;
	
	if ((stat_index < 0) || (stat_index >= OmsC_Qm_Max_Stat_Index))
		FOUT;
	
	/* Check if the statistic is being probed at all	*/
	/* even if it has a valid dimension.				*/
	if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle) == OPC_TRUE)
		{
		qinfo_ptr->queue_stats [stat_index].value_lptr = op_prg_list_create ();
		qinfo_ptr->queue_stats [stat_index].shandle = dim_shandle;		
		
		if (stat_index == OmsC_Qm_Queuing_Delay_Jitter)
			qinfo_ptr->qdelay_stat_data_ptr = oms_stat_info_create();
		}
	else
		{
		qinfo_ptr->queue_stats [stat_index].value_lptr = OPC_NIL;
		qinfo_ptr->queue_stats [stat_index].shandle = OPC_NIL;		
		
		if (stat_index == OmsC_Qm_Queuing_Delay_Jitter)
			qinfo_ptr->qdelay_stat_data_ptr = OPC_NIL;
		}
	
	FOUT;
	}
	

OMSC_EXPORT int
oms_qm_stat_time_value_compare (const void *stat_value_ptr_1,
	const void* stat_value_ptr_2)
	{
	OmsT_Qm_Stat_Value* stat_value_ptr1;
	OmsT_Qm_Stat_Value* stat_value_ptr2;
	
	FIN (oms_qm_stat_time_value_compare (stat_value_ptr1, stat_value_ptr2));
	
	stat_value_ptr1 = (OmsT_Qm_Stat_Value*) stat_value_ptr_1;
	stat_value_ptr2 = (OmsT_Qm_Stat_Value*) stat_value_ptr_2;
		
	if (stat_value_ptr1->time < stat_value_ptr2->time)
		{
		FRET (1);
		}
	else if (stat_value_ptr1->time > stat_value_ptr2->time)
		{
		FRET (-1);
		}
	else
		{
		FRET (0);
		}
	}
		
OMSC_EXPORT void
oms_qm_statistics_store (OmsT_Qm_Info* qm_info,
	OmsT_Qm_Queue_Info* q_info_ptr, double stat_time, 
	double q_delay, double pk_size_bits)
	{
	double					qdelay_jitter;
	Pmohandle				pmh;
	OmsT_Dim_Stat_Handle 	dim_shandle;
	
	/** This function is used to store data points for various queue	**/
	/** statistics in a time-sorted manner. Also, this function is used	**/
	/** only during micro-simulation.									**/
	
	/** This function is used both on a packet arrival and departure. 	**/
	/** Queuing delay stat is updated only on a packet departure. The	**/
	/** argument q_delay is set to OPC_DBL_UNDEF when called on packet  **/
	/** arrival. It is set to OPC_DBL_INFINITY on packet drop.		**/
	FIN (oms_qm_statistics_store (qm_info, qinfo_ptr, stat_time, qdelay));	

	/* Pool memory handle for stats storage */
	pmh	= qm_info->mu_sim_info_ptr->stats_pmh;
	
	/* Store q_size in bytes */
	dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Buffer_Size_Bytes].shandle;
	if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
		{
		/* Allocate memory and store (q_size, time) */
		oms_qm_statistics_store_core (pmh, stat_time, 
			oms_buffer_num_bytes_get (q_info_ptr->buffer_handle),
			q_info_ptr->queue_stats [OmsC_Qm_Buffer_Size_Bytes].value_lptr,
			dim_shandle, 0);
		}
	
	dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Buffer_Size_Packets].shandle;	
	if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
		{
		/* Allocate memory and store (q_size, time) */
		oms_qm_statistics_store_core (pmh, stat_time,
			oms_buffer_num_packets_get (q_info_ptr->buffer_handle),			
			q_info_ptr->queue_stats [OmsC_Qm_Buffer_Size_Packets].value_lptr,
		    dim_shandle, 0);
		}

	if (q_delay != OPC_DBL_INFINITY && q_delay != OPC_DBL_UNDEF)
		{
		/******* It is a packet departure ******/
		/* Update traffic sent statistics */
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Sent_Pps].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			/* Allocate memory to store (pkt_count, time) */
			oms_qm_statistics_store_core (pmh, stat_time, 1.0,
				q_info_ptr->queue_stats [OmsC_Qm_Traffic_Sent_Pps].value_lptr,
				dim_shandle, 1);
			}
		
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Sent_Bps].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			/* Allocate memory to store (pkt_size, time) */
			oms_qm_statistics_store_core (pmh, stat_time, pk_size_bits,
				q_info_ptr->queue_stats [OmsC_Qm_Traffic_Sent_Bps].value_lptr,
				dim_shandle, 1);
			}
		
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Buffer_Queuing_Delay].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			/* Allocate memory and store (q_delay, time) */
			oms_qm_statistics_store_core (pmh, stat_time, q_delay,
				q_info_ptr->queue_stats [OmsC_Qm_Buffer_Queuing_Delay].value_lptr,
				dim_shandle, 0);
			}
		
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Queuing_Delay_Jitter].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			qdelay_jitter = oms_stat_point_deviance_obtain (
				q_info_ptr->qdelay_stat_data_ptr, q_delay);
			
			/* Allocate memory and store (q_delay, time) */
			oms_qm_statistics_store_core (pmh, stat_time, qdelay_jitter,
				q_info_ptr->queue_stats [OmsC_Qm_Queuing_Delay_Jitter].value_lptr,
				dim_shandle, 0);
			
			oms_stat_sample_add	(q_info_ptr->qdelay_stat_data_ptr, q_delay);			
			}
		
		FOUT;
		}
	
	if (q_delay == OPC_DBL_INFINITY)
		{
		/******* It is a packet drop ********/
		/* Update packets dropped statistics */
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Dropped_Pps].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			/* Allocate memory to store (pkt_drop_count, time) */
			oms_qm_statistics_store_core (pmh, stat_time, 1.0,
				q_info_ptr->queue_stats [OmsC_Qm_Traffic_Dropped_Pps].value_lptr,
				dim_shandle, 1);
			}
		
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Dropped_Bps].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			/* Allocate memory to store (pkt_drop_count_in_bits, time) */
			oms_qm_statistics_store_core (pmh, stat_time, pk_size_bits,
				q_info_ptr->queue_stats [OmsC_Qm_Traffic_Dropped_Bps].value_lptr,
				dim_shandle, 1);
			}
			
		/* Do not break here. Continue to next case and update packet*/
		/* received statistics as well when packets are being dropped*/
		}

	/***** It is a packet arrival *****/	
	/* Update packet received statistics */
	dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Rcvd_Pps].shandle;
	if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
		{
		/* Allocate memory to store (pkt_count, time) */
		oms_qm_statistics_store_core (pmh, stat_time, 1.0,
			q_info_ptr->queue_stats [OmsC_Qm_Traffic_Rcvd_Pps].value_lptr,
			dim_shandle, 1);
		}
	
	dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Rcvd_Bps].shandle;
	if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
		{
		/* Allocate memory to store (pkt_size, time) */
		oms_qm_statistics_store_core (pmh, stat_time, pk_size_bits,
			q_info_ptr->queue_stats [OmsC_Qm_Traffic_Rcvd_Bps].value_lptr,
			dim_shandle, 1);
		}
	
	FOUT;
	}

static void
oms_qm_statistics_store_core (Pmohandle pmh, double stat_time, double value, 
	List* value_lptr, OmsT_Dim_Stat_Handle shandle, Boolean write_zero_after_value)
	{
	OmsT_Qm_Stat_Value*		value_ptr = OPC_NIL;
	int						index;
	
	/** Function to write stat values in respective stat handles	**/
	/** If the list storing data points exceed certain size, write	**/
	/** the first dump_limit data points to respective stat handle. **/
	/** This will limit the list sizes and hence mem. requirement.  **/
	FIN (oms_qm_statistics_store_core (pmh, stat_time, value, value_lptr, shandle));
	
	/* Check for list size and dump few data points if necessary */
	if (op_prg_list_size (value_lptr) > OMSC_QM_STATS_LIST_THRESHOLD)
		{
		for (index = 0; index < OMSC_QM_STATS_DUMP_LIMIT; index ++)
			{
			value_ptr = (OmsT_Qm_Stat_Value *) 
				op_prg_list_remove (value_lptr, OPC_LISTPOS_HEAD);
					
			Oms_Dim_Stat_Write_T (shandle, value_ptr->value, value_ptr->time);
			
			/* Write a ZERO to stat handle after writing value. */
			/* This is done for those statistics whose values 	*/
			/* need to be denoted as pulses.					*/
			if (write_zero_after_value)
				Oms_Dim_Stat_Write_T (shandle, 0.0, value_ptr->time);
			
			op_prg_mem_free (value_ptr);
			
			value_ptr = OPC_NIL;
			}
		}
	
	/* Allocate memory and store data point */
	if (Oms_Dim_Stat_Handle_Is_Valid (shandle))
		{
		value_ptr = (OmsT_Qm_Stat_Value *) op_prg_pmo_alloc (pmh);
		value_ptr->time  = stat_time;
		value_ptr->value = value;	
		op_prg_list_insert_sorted (value_lptr, value_ptr, oms_qm_stat_time_value_compare);
		}
	
	FOUT;
	}


OMSC_EXPORT void
oms_qm_queuing_scheme_name_get (OmsT_Qm_Queuing_Scheme qscheme_index, char* sch_name)
	{	
	static const char*	qsch_name [] =
		{	"FIFO",
			"WFQ",
			"PQ",
			"CQ",
			"WRR",
			"RR",
			"MWRR",
			"DWRR",
			"MDRR"
		};
	
	/** Given a queueing scheme enum, return its string */
	FIN (oms_qm_queuing_scheme_name_get (OmsT_Qm_Queuing qscheme, sch_name));
	
	strcpy (sch_name, qsch_name [qscheme_index]);
	
	FOUT;
	}


OMSC_EXPORT void
oms_qm_warn (const char* msg_str1)
    {
    /** Prints out an error message  **/
    FIN (oms_qm_warn (char* msg_str));

    /* End the simulation.  */
    op_sim_message (msg_str1, OPC_NIL);

    FOUT;
    }

OMSC_EXPORT void
oms_qm_error (const char* msg_str1, const char* msg_str2)
    {
    /** Prints out an error message and ends the simulation. **/
    FIN (oms_qm_error (char* msg_str));

    /* End the simulation.  */
    op_sim_end ("Simulation Terminated by OMS Queue Manager (OMS_QM)",
                msg_str1, msg_str2, OPC_NIL);

    FOUT;
    }

/*  ----------- Internal Functions ------------------ */

static double
oms_qm_finish_time_compute (int queue_id, OmsT_Qm_Info* wfq_info, 
	OmsT_Qm_Queue_Pool* qpool_ptr)
	{
	double		finish_time, arrival_time, service_rate;
	double		previous_finish_time, weight;
	Packet *	pkptr;
	Ici *		ici_ptr;
	double		attrib_value_dbl;
	
	/** This function calculate the finish time for the head packet		**/
	/** in the specified queue. The finish time is the hypothetical		**/ 
	/** time at which the packet processing would be completed if it	**/
	/** was sent as soon as it arrives.									**/
	FIN (oms_qm_finish_time_compute (queue_id, wfq_info));

	/* Get the service_rate.*/
	service_rate = wfq_info->service_rate;

	/* Get the pointer to the packet in the subqueue corresponding to the class.	*/
	pkptr = (Packet *)oms_buffer_access (qpool_ptr->queue_info_parray[queue_id]->buffer_handle, 
		0, OPC_NIL);
	
	if (pkptr == OPC_NIL)
		{
		oms_qm_error ("Unable to access the queue", "");	
		}

	/* Get the ICI associated to the packet.	*/
	if ((ici_ptr = op_pk_ici_get (pkptr)) == OPC_NIL)
		{
		oms_qm_error ("Unable to get the ICI", "");
		}

	/* Get the weight of the queue.	*/
	(OMS_ATTRIBUTE_GET_FUNC (wfq_info->arch_type)) (qpool_ptr, OmsC_Qm_Weight, 
		queue_id, &attrib_value_dbl);

	weight = attrib_value_dbl / qpool_ptr->total_weight;

	/* Get the arrival time in the ICI field.	*/
	op_ici_attr_get_dbl (ici_ptr, "virtual_arrival_time", &arrival_time);

	/* Get the finish time of the last packet sent in the queue.	*/
	previous_finish_time = ((OmsT_Qm_WFQ_Vars*) qpool_ptr->
		queue_info_parray[queue_id]->qscheme_vars_ptr)->previous_finish_time;
	
	/* According to the WFQ equation we choose the maximum between	*/
	/* the arrival time and previous finish time of the queue.		*/
	if (previous_finish_time > arrival_time)
		{
		arrival_time = previous_finish_time;  
		}

	/* Calculate the finish time according to the WFQ equation.	*/
	finish_time = arrival_time + op_pk_total_size_get (pkptr) / service_rate / weight;

	/* Return the finish time.	*/
	FRET (finish_time);
	}


OMSC_EXPORT Boolean 
oms_qm_red_packet_drop (double	avge_queue_size, int red_status,
	OmsT_Qm_RED_Queue_Params* red_queue_params_ptr, int dscp)
	{
	int     ip_precedence;
	int     discard_class;
	int     i, num_entries;
	int		min_threshold, max_threshold, mark_prob_denominator;
	double	random_number, dropping_probability;
	
	Boolean	match_found = OPC_FALSE;
    OmsT_Qm_RED_Class_Params* red_class_params_ptr = OPC_NIL; 
    OmsT_Qm_RED_Class_Params* default_red_class_params_ptr = OPC_NIL; 
    OmsT_Qm_Property_Type  red_match_property = OmsC_Qm_Ip_Precedence;	

	/** This function uses the Random Early Detection (RED)	**/
	/** congestion avoidance mechanism that takes advantage	**/
	/** of TCP's congestion control mechanism.				**/
	/** By randomly dropping packets prior to periods of	**/
	/** high congestion, RED tells the packet source to		**/
	/** decrease its transmission rate.						**/
	/** This function returns whether a packet should be	**/
	/** randomly dropped or not.							**/
	FIN (oms_qm_red_packet_drop (qm_info, queue_id, tos, drop_precedence));
		
	/* Cache the match property. */
	red_match_property = red_queue_params_ptr->match_property;
	
	/* Get the number of RED class parameter entries. */
    num_entries = op_prg_list_size(red_queue_params_ptr->red_class_params_lptr);
	
	/* Find the first matching class. */
	for(i = 0; i < num_entries; i++)
        {
        red_class_params_ptr = (OmsT_Qm_RED_Class_Params *) 
                                op_prg_list_access (red_queue_params_ptr->red_class_params_lptr, i);

        /* If this is the default policy, then cach the pointer for possible */
        /* reuse further down (when no matching policy is found).            */
        if(red_class_params_ptr->match_value == OmsC_Qm_Best_Effort)
            default_red_class_params_ptr = red_class_params_ptr;

        switch(red_match_property)
            {
            case OmsC_Qm_Discard_Class:
				/* This treatment of the discard class is erroneosu and requires        */
                /* further research and support. Cisco docs specify that discard class  */
                /* values are between 0 and 7. However, it is not clear where in the    */
                /* packet these values are embedded. We treat the discard classes here  */
                /* as follows: AF11, AF21, and AF31 all have a disrcard class of 1.     */
                /* DSCP AF11 in binary is 00101000. The discard class (1, 2, or 3)      */
                /* is given by the 4th and 5th bits (01 for AF11). This is obtained by  */
                /* masking the DSCP with 00011000 == 24 and shifting the result 3 bits  */
                /* to the right.                                                        */
                discard_class = (int) ((dscp & 24 ) >> 3);
                if(red_class_params_ptr->match_value == discard_class)
                    match_found = OPC_TRUE;
                break;

            case OmsC_Qm_Dscp:
                if(red_class_params_ptr->match_value == dscp)
                    match_found = OPC_TRUE;
                break;

            case OmsC_Qm_Ip_Precedence:
				/* DSCP AF11 in binary is 00101000. The IP Precedence (0 to 7)  */
                /* is given by the first three bits (001 for AF11). This is     */
                /* obtained by shifting the DSP 5 bits to the right, which is   */
                /* equivalent to dividing it by 2^5 == 32.                      */
                ip_precedence = (int) dscp/32;
                if(red_class_params_ptr->match_value == ip_precedence)
                    match_found = OPC_TRUE;
                break;
			default:
				break;
            }
        
        if(match_found == OPC_TRUE)
            break;
        }

    /* If no match was found, then apply the default policy. */
    if (match_found == OPC_FALSE)
		{
		/* If a default RED class has not been found, then do not drop the packet.	*/
		if (OPC_NIL == default_red_class_params_ptr)
			{
			FRET (OPC_FALSE);
			}

        red_class_params_ptr = default_red_class_params_ptr; 
		}

    /* Get the maximum threshold.	*/
    max_threshold = red_class_params_ptr->maximum_threshold;
    
    /* Get the minimum threshold.   */ 
    min_threshold = red_class_params_ptr->minimum_threshold;
    
    /* Get the mark probability denominator. This is the 	*/
    /* fraction of packets dropped when the average queue	*/
    /* size depth is at the maximum threshold.				*/
	mark_prob_denominator = red_class_params_ptr->mark_probability_denominator;
	
    /* If original WRED is enabled, the minimum threshold depends on the IP precedence.    */
    /* The values for the precedences fall between the minimum threshold and the maximum   */
    /* threshold. OMSC_WRED is set only in IP QoS Config icon. The following code executes */
    /* for the legacy setting.                                                             */
    if (red_status == OMSC_WRED)
    	{
        /* Extract the IP precedence from the ToS/DSCP value; the IP precedence is encoded in  */
    	/* the first three bits of the ToS/DSCP byte */
    	ip_precedence = (int) dscp/32;
    	
    	min_threshold = min_threshold + (max_threshold - min_threshold) * ip_precedence/ 7;      
    	}
    
    /* If the average queue size falls between the minimum	*/
    /* and the maximum threshold, the packet is randomly	*/
    /* dropped.												*/
    if ((avge_queue_size >= min_threshold) && (avge_queue_size < max_threshold))
    	{
    	/* Get the probability to drop the packet.	*/
    	dropping_probability = 
    		1.0 / mark_prob_denominator * (avge_queue_size - min_threshold) / (max_threshold - min_threshold);
    
    	/* Get a random number.	*/
    	random_number = op_dist_uniform (1.0);
    
    	FRET ((Boolean) (random_number <= dropping_probability));
    	}
    else	
    	{
    	FRET ((Boolean) (avge_queue_size >= max_threshold));
    	}
	}
	

OMSC_EXPORT void
oms_qm_red_vars_create (OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Qm_Queue_Info* qinfo_ptr, int qindex)
	{
	int					red_status;
	OmsT_Qm_RED_Vars*	red_vars_ptr = OPC_NIL;	
	static Pmohandle	red_vars_pmhandle = OPC_PMO_INVALID;
	
	/** Function to allocate memory which will	**/
	/** store RED run-time variables.			**/
	FIN (oms_qm_red_vars_create (OmsT_Qm_Queue_Info* qinfo_ptr));
	
	(OMS_ATTRIBUTE_GET_FUNC (qpool_ptr->qmgmt_info_ptr->arch_type)) (qpool_ptr, 
		OmsC_Qm_RED_Status, qindex, &red_status);
	
	if (red_status == OMSC_NO_RED)
		FOUT;
	
	if (red_vars_pmhandle == OPC_PMO_INVALID)
		{
		red_vars_pmhandle = op_prg_pmo_define ("OMS QM RED Variables",
			sizeof (OmsT_Qm_RED_Vars), 10);
		
		if (red_vars_pmhandle == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define pool memory for RED Variables", "");
		}

	red_vars_ptr = (OmsT_Qm_RED_Vars*) op_prg_pmo_alloc (red_vars_pmhandle);
	
	if (red_vars_ptr == OPC_NIL)
		oms_qm_error ("Unable to allocate memory for RED Variables", "");
	
	red_vars_ptr->average_queue_size = 0.0;
	red_vars_ptr->start_idle_time = 0.0;

	/* Store this new memory in Queue Info DS */
	qinfo_ptr->drop_policy_vars_ptr = (void*) red_vars_ptr;
	
	FOUT;
	}



OMSC_EXPORT void
oms_qm_red_variables_update (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, 
	int q_id, double current_time)
	{
	int 	red_status;
	
	/** RED Variables update is performed from Packet Dequeue procedure 	**/
	/** when a processor is idle and there are no more packets to service.	**/
	FIN (oms_qm_red_variables_update (qm_info, qpool_ptr, qid, cur_time));
	
	(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, 
		OmsC_Qm_RED_Status, q_id, &red_status);

	if (red_status == OMSC_NO_RED)
		FOUT;
	
	/* Keeps the last idle time for RED to compute the average queue size.	*/
	((OmsT_Qm_RED_Vars *) qpool_ptr->queue_info_parray [q_id]->
		drop_policy_vars_ptr)->start_idle_time = current_time;
	
	FOUT;
	}
	
OMSC_EXPORT void
oms_qm_red_variables_delete (OmsT_Qm_Queue_Info* qinfo_ptr)
	{
	FIN (oms_qm_red_variables_delete (OmsT_Qm_Queue_Info* qinfo_ptr));
	
	op_prg_mem_free ((OmsT_Qm_RED_Vars*) qinfo_ptr->drop_policy_vars_ptr);
	
	FOUT;
	}

#if 0

static double
oms_qm_element_size_get (void* elem_ptr)
	{
	Packet* pkptr = (Packet *) elem_ptr;	
	FIN (oms_qm_element_size_get (element));
	
	FRET (op_pk_total_size_get (pkptr));
	}
	
static void
oms_qm_element_destroy (void* elem_ptr)
	{
	FIN (oms_qm_element_destroy (elem_ptr));
	
	op_pk_destroy ((SimT_Packet*) elem_ptr);
	
	FOUT;
	}

static const char *
oms_qm_element_trace_set (void * elem_ptr)
    {
    Packet* qm_elem_ptr = (Packet *) elem_ptr;	
    static char trace_buffer [40];

    /** Return the packet id for ODB tracing in oms_buffer **/
    FIN (oms_qm_element_trace_set (pkptr));

    sprintf (trace_buffer, SIMC_PK_ID_FMT, op_pk_id (qm_elem_ptr));

    FRET ((const char*) trace_buffer);
    }
#endif


OMSC_EXPORT Packet*
oms_qm_packet_extract_handler (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* qinfo_ptr, 
	int dequeue_id, double* svc_compl_t_ptr, double* deq_t_ptr)
	{
	Compcode	converge_status = OPC_COMPCODE_FAILURE;
	Packet*		pkptr = OPC_NIL;
	Ici*		oms_qm_ici_ptr = OPC_NIL;
	double		cur_pkt_insert_time = 0.0;
	double		cur_pkt_svc_compl_time = 0.0;
	double		q_delay = 0.0, pkt_dequeue_time = 0.0;
	char		str1 [128];
	int			buffer_pool_num_pkts = 0;
	double		svc_time = 0.0;	
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool*     parent_pool_ptr = OPC_NIL;
#ifndef	OPD_NO_DEBUG
	char		qm_trace [64], mu_sim_trace [64];
	char		str2 [128], str3 [128], str4 [128];
#endif

	/** Function to extract packet and update statistics. It also checks	**/
	/** for convergence of queue sizes. This procedure is called by Oms_Qm_	**/
	/** _Packet_Dequeue and on packet enqueue when processor was found idle.**/
	FIN (oms_qm_packet_extract_handler (<args>));

	/* Cache the micro simulation information */
	mu_sim_info_ptr = qm_info->mu_sim_info_ptr;

#ifndef	OPD_NO_DEBUG	
	/* Compose the debug labels.				*/
	sprintf (qm_trace, "oms_qm_%d", qm_info->interface_index);
	sprintf (mu_sim_trace, "micro_sim_%d", qm_info->interface_index);
#endif
	
	/* Extract packet at head of queue; service	*/
	/* of this packet begins now.				*/
	pkptr = (Packet *)oms_buffer_dequeue (qinfo_ptr->buffer_handle, 0, 0.0);
	
	/* Cache the parent pool pointer                */
	parent_pool_ptr = qinfo_ptr->parent_queue_pool_ptr;

	/* Indicate to QM client that a packet has been dequeued */
	qm_info->signal = OmsC_Qm_Dequeue_Packet;

	/* Update the pool in service at the root-level */
	qm_info->qpool_in_service_ptr = parent_pool_ptr;
	
	/* Get packet arrival time */
	oms_qm_ici_ptr = op_pk_ici_get (pkptr);
	op_ici_attr_get_dbl (oms_qm_ici_ptr, "arrival_time", &cur_pkt_insert_time);

	/* Compute the time needed to service the extracted packet */
	svc_time = (OMS_SERVICE_TIME_GET_FUNC (qm_info->arch_type)) (qm_info, pkptr);
		
	/* Update departure time */
	if (qm_info->prev_pkt_departure_time <= cur_pkt_insert_time)
		{
		/* This packet arrived after previous packet departure from this interface*/
		
		/* This condition will be encountered in micro-sim only */
		pkt_dequeue_time = (OMS_DEQUEUE_TIME_GET_FUNC (qm_info->arch_type))
			(qm_info, cur_pkt_insert_time, qm_info->prev_pkt_departure_time);		
		}
	else
		{
		/* This packet arrived before previous packet departed from this interface	*/		
		pkt_dequeue_time = qm_info->prev_pkt_departure_time;
		}

	/* Compute packet service completion time */
	cur_pkt_svc_compl_time = pkt_dequeue_time + svc_time;
		
	/* Compute packet queuing delay */
	q_delay = pkt_dequeue_time - cur_pkt_insert_time;
	
	/* Update arguments that will be accessed by invoker */
	if (svc_compl_t_ptr != OPC_NIL)
		*svc_compl_t_ptr = cur_pkt_svc_compl_time;
	
	if (deq_t_ptr != OPC_NIL)
		*deq_t_ptr = pkt_dequeue_time;
	
	/* Update qscheme specific variables on packet dequeue on all pools */
	/* along this branch, back until the root of the queue pool.		*/
	oms_qm_pool_branch_update (qinfo_ptr, pkptr);

	/** Update statistics on packet dequeue */
	if (qinfo_ptr->bgutil_active && mu_sim_info_ptr->called_by_sue)
		{
		if (cur_pkt_svc_compl_time > mu_sim_info_ptr->q_clock_time)
			{
			/* Set a flag to make this packet the last 	*/
			/* to depart during a micro-sim interval	*/
			mu_sim_info_ptr->finish_flags = SET_DEPARTURES_DONE (mu_sim_info_ptr->finish_flags);
			}
	
		/**** Store the (q_size, time) info in a list ****/
		oms_qm_statistics_store (qm_info, qinfo_ptr,
			pkt_dequeue_time, q_delay, op_pk_total_size_get (pkptr));				

		/* Check if q_sizes have converged */
		/* before this packet was dequeued.*/
		converge_status = oms_qm_convergence_check (qm_info, qinfo_ptr, pkt_dequeue_time, 
			oms_buffer_num_packets_get (qinfo_ptr->buffer_handle) + 1.0);
		
		if ((converge_status == OPC_COMPCODE_SUCCESS) &&
			(mu_sim_info_ptr->called_by_sue))
			{
			sprintf (str1, "Convergence reached at [%f] seconds in dequeue\n", pkt_dequeue_time);

			if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
				fprintf (mu_sim_info_ptr->cvg_fptr, str1);
				
#ifndef	OPD_NO_DEBUG
			if (LTRACE_MICRO_SIM || op_prg_odb_ltrace_active (mu_sim_trace))
				op_prg_odb_print_major (str1, OPC_NIL);
#endif
			
			/* Set the flag notifying the microsim that convergence occured. */
			mu_sim_info_ptr->cnvg_flags = SET_Q_SIZE_CNVG_DEQUEUE (mu_sim_info_ptr->cnvg_flags);
			}
		}
	else
		{
		/* While outside SUE or non-bgutil queue 		*/
		/* Statistics will be written at current_time 	*/				
		oms_qm_statistics_update (qinfo_ptr, q_delay, pkptr, OmsC_Qm_Send_Packet);
		}
		
	if (op_pk_encap_flag_is_set (pkptr, OMSC_MICRO_SIM_PACKET_MARKER))			
		{
		/** This is a micro-sim packet **/
		/* This condition will be encountered in micro-sim only */
	
#ifndef	OPD_NO_DEBUG
		/* Prepare string for diagnostics */
		sprintf (str4, "Micro-sim packet of size [%d] is being dequeued", 
			(int) op_pk_total_size_get (pkptr));
#endif
		
		/* Update the counter tracking the number of */
		/* micro-sim packets in the interface buffer */
		mu_sim_info_ptr->num_mu_sim_packets --;
		
		/* Destroy its ICI and the packet */
		oms_qm_ici_ptr = op_pk_ici_get (pkptr);
		op_ici_destroy (oms_qm_ici_ptr);
		op_pk_destroy (pkptr);			
		pkptr = OPC_NIL;

		/* Update micro-simulation variable */
		qm_info->prev_pkt_departure_time = cur_pkt_svc_compl_time;				
		
		/* Advance the micro-sim clock on a packet departure */
		mu_sim_info_ptr->q_tick = cur_pkt_svc_compl_time; 
		}
#ifndef	OPD_NO_DEBUG
	else
		{
		/** This is an explicit packet.	**/		
		
		/* Prepare string for diagnostics */		
		sprintf (str4, "Real packet of size [%d] is being dequeued", 
			(int) op_pk_total_size_get (pkptr));
		}	

	if (LTRACE_QM || LTRACE_MICRO_SIM ||
		op_prg_odb_ltrace_active (qm_trace) || 		
		op_prg_odb_ltrace_active (mu_sim_trace))
		{
		sprintf (str1, "Packet dequeued from queue id [%d]", dequeue_id);
		sprintf (str2, "Packet will complete service at [%f secs]", cur_pkt_svc_compl_time);
		sprintf (str3, "Size of queue id [%d] now is [%f]", dequeue_id, 
			oms_buffer_num_elements_get (qinfo_ptr->buffer_handle));			
				
		op_prg_odb_print_major (str4, str1, str2, str3, OPC_NIL);
		}	
#endif
	
	/* If there more micro sim packets in this queue and if */
	/* if the q_tick has crossed current_time, we need to 	*/
	/* start servicing packets in the regular mode.			*/
	if (qinfo_ptr->bgutil_active)
		{
		if (!mu_sim_info_ptr->called_by_sue)
			{
			buffer_pool_num_pkts = oms_buffer_pool_num_packets_get (qm_info->buffer_pool_handle);			
			
			if (buffer_pool_num_pkts > mu_sim_info_ptr->num_mu_sim_packets ||
				buffer_pool_num_pkts == 0)
				{
				/* The queues are being serviced in free-flow mode */
				mu_sim_info_ptr->q_state_freeze = OPC_FALSE;

				/* Allow service of micro-sim packets in real time 	*/
				/* only if explicit packets exist in the system.   	*/		
				/* If this is a real-packet, QM client code will 	*/
				/* schedule an interrupt.							*/
				if (pkptr == OPC_NIL)
					{
					(OMS_PKT_DEQUEUE_SCHEDULE(qm_info->arch_type)) (pkptr, 
						qinfo_ptr->parent_queue_pool_ptr, cur_pkt_svc_compl_time); 
					}
				}
			else
				{
				/* If there are only micro-sim packets and no explicit */
				/* packets in the interface buffer, freeze the q state */ 
				mu_sim_info_ptr->q_state_freeze = OPC_TRUE;
				
#ifndef	OPD_NO_DEBUG
				if (MU_SIM_TRACE_ACTIVE (qm_info->interface_index))
					op_prg_odb_print_major ("System Freeze Mode",
						"Only micro-sim packets are present in system", OPC_NIL);
#endif
				}
			
			/* Mark the processor to be busy in either case */
			qm_info->processor_busy = OPC_TRUE;			
			}
		}
	
	FRET (pkptr);
	}


OMSC_EXPORT void
oms_qm_statistics_update (OmsT_Qm_Queue_Info* q_info_ptr, 
	double q_delay, Packet* pkptr, OmsT_Qm_Signal signal)
	{
	double 		q_delay_jitter = 0.0;
	double		pk_size = 0.0;
	OmsT_Dim_Stat_Handle dim_shandle;
	
	/** Update queue statistics for current time. This function is 		**/
	/** called on packet arrival, departure and when dropped.			**/
	/** 	- On packet drop, drop and traffic rcvd stats are updated.	**/
	/** 	- On packet enq, traffic rcvd and queue size stats updated.	**/
	/** 	- On packet deq, traffic sent, queue size and queue delay 	**/
	/** 	  stats are updated.										**/
	FIN (oms_qm_statistics_update (qinfo_ptr, q_delay, pkptr));
	
	/* Check if statistics for this queue has been registered */
	if (!q_info_ptr->stats_regd)
		FOUT;
	
	pk_size = (double) op_pk_total_size_get (pkptr);
	
	switch (signal)
		{
		case OmsC_Qm_Dropped_Packet:
			{
			/* Write statistics indicating traffic dropped */
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Dropped_Pps].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle, 1.0);
				Oms_Dim_Stat_Write (dim_shandle, 0.0);
				}
		
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Dropped_Bps].shandle;	
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle, (double) pk_size);
				Oms_Dim_Stat_Write (dim_shandle, 0.0);
				}		
			}
	
		case OmsC_Qm_Queued_Packet:
			{
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Rcvd_Pps].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle, 1.0);
				Oms_Dim_Stat_Write (dim_shandle, 0.0);				
				}
			
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Rcvd_Bps].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle, (double) pk_size);
				Oms_Dim_Stat_Write (dim_shandle, 0.0);
				}
			
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_RED_Avg_Queue_Size].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle,
					(double)((OmsT_Qm_RED_Vars*) q_info_ptr->drop_policy_vars_ptr)->average_queue_size);
				}
			
			break;
			}

		case OmsC_Qm_Send_Packet:
			{
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Buffer_Queuing_Delay].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle, (double) q_delay);
				}
			
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Queuing_Delay_Jitter].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				q_delay_jitter = oms_stat_point_deviance_obtain (
					q_info_ptr->qdelay_stat_data_ptr, (double) q_delay);
			
				Oms_Dim_Stat_Write (dim_shandle,  (double) q_delay_jitter);
			
				oms_stat_sample_add	(q_info_ptr->qdelay_stat_data_ptr, q_delay);		
				}
			
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Sent_Pps].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle, 1.0);
				Oms_Dim_Stat_Write (dim_shandle, 0.0);
				}
			
			dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Traffic_Sent_Bps].shandle;
			if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
				{
				Oms_Dim_Stat_Write (dim_shandle, (double) pk_size);
				Oms_Dim_Stat_Write (dim_shandle, 0.0);
				}
			
			break;
			}
		default:
			break;	
		}
	
	if ((signal == OmsC_Qm_Queued_Packet) ||
		(signal == OmsC_Qm_Send_Packet))
		{
		/* Store q_size in bytes */
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Buffer_Size_Bytes].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			Oms_Dim_Stat_Write (dim_shandle,
				(double) oms_buffer_num_bytes_get (q_info_ptr->buffer_handle));
			}
	
		/* Store q_size in packets */
		dim_shandle = q_info_ptr->queue_stats [OmsC_Qm_Buffer_Size_Packets].shandle;
		if (Oms_Dim_Stat_Handle_Is_Valid (dim_shandle))
			{
			Oms_Dim_Stat_Write (dim_shandle,
				(double) oms_buffer_num_packets_get (q_info_ptr->buffer_handle));
			}
		}
	
	FOUT;
	}
	
static void
oms_qm_statistics_transfer (OmsT_Qm_Info * qm_info)
	{
	OmsT_Qm_Queue_Pool*	qpool_ptr = OPC_NIL;
	/* Transfer stat data points collected	*/
	/* from each queue to the stathandles.	*/
	FIN (oms_qm_statistics_transfer (qm_info));
	
	qpool_ptr = qm_info->child_queue_pool_ptr;

	oms_qm_visit_all_queues (qpool_ptr, 
		oms_qm_statistics_transfer_core, OPC_NIL, OPC_NIL);
	
	FOUT;
	}

static void
oms_qm_statistics_transfer_core (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* PRG_ARG_UNUSED (data_ptr), Boolean* PRG_ARG_UNUSED (break_cond_ptr))	
	{
	int		stat_index;
	List*	stat_lptr = OPC_NIL;
	
	OmsT_Qm_Stat_Value* value_ptr = OPC_NIL;

	/* During micro-simulation, data points for q_delay and */
	/* q_size statistics  are stored in a time sorted list. */
	/* Transfer those data points to stathandles.			*/
	FIN (oms_qm_statistics_transfer_core (qinfo_ptr, data_ptr, break_cond_ptr));
	
	for (stat_index = 0; stat_index < OmsC_Qm_Max_Stat_Index; stat_index ++)
		{
		if (!updt_q_info_ptr->bgutil_active)
			{
			continue;
			}
		else if (Oms_Dim_Stat_Handle_Is_Valid (updt_q_info_ptr->queue_stats [stat_index].shandle))
			{
			stat_lptr = updt_q_info_ptr->queue_stats [stat_index].value_lptr;

			while (op_prg_list_size (stat_lptr) > 0)
				{
				value_ptr = (OmsT_Qm_Stat_Value *) 
					op_prg_list_remove (stat_lptr, OPC_LISTPOS_HEAD);
					
				Oms_Dim_Stat_Write_T (updt_q_info_ptr->queue_stats [stat_index].shandle, 
					value_ptr->value, value_ptr->time);
					
				/* As traffic sent/rcvd/dropped stats are collected as pulses,	*/
				/* each data point should be followed by a value 0.0			*/
				switch (stat_index)
					{
					case OmsC_Qm_Traffic_Sent_Pps:
					case OmsC_Qm_Traffic_Sent_Bps:
					case OmsC_Qm_Traffic_Rcvd_Pps:
					case OmsC_Qm_Traffic_Rcvd_Bps:
					case OmsC_Qm_Traffic_Dropped_Pps:
					case OmsC_Qm_Traffic_Dropped_Bps:
						Oms_Dim_Stat_Write_T (updt_q_info_ptr->queue_stats [stat_index].shandle,
							0.0, value_ptr->time);
						break;
					}
					
				op_prg_mem_free (value_ptr);
				}
			}
		}
	
	FOUT;
	}

OMSC_EXPORT void
oms_qm_initialize_all_pools (OmsT_Qm_Queue_Pool* qpool_ptr, double current_time)
	{
	int					ith_queue, ith_pool;
	OmsT_Qm_Queue_Info* updt_q_info_ptr = OPC_NIL;	
	OmsT_Qm_Queue_Pool*	ith_pool_ptr = OPC_NIL;
	
	/** Pools maintain 															**/
	/**	  1. Pool-wide qscheme variables (common to all its queues/sub-pools)	**/
	/**	     These are based on this pool's qscheme.							**/		
	/**	  2. Pool-local qscheme variables (specific to this sub-pool)			**/
	/**      These are based on this pool's parent qscheme.						**/
	/**																			**/
	/**	Queues maintain															**/
	/**   1. Queue-local qscheme variables (specific to this queue).			**/	
	/**      These are based on parent pool's qscheme.							**/
	
	/** This function initializes all the qscheme variables mentioned above.	**/
	/** This function is not used by micro-sim.									**/	
	FIN (oms_qm_initialize_all_pools (qpool_ptr));

	/* Initialize this pool's pool-wide variables */
    qpool_ptr->total_weight          	= 0.0;
	qpool_ptr->last_real_time			= current_time;         
	qpool_ptr->last_virtual_time		= 0.0;      
	qpool_ptr->total_active_weight		= 0;    
	qpool_ptr->cq_current_byte_count	= 0;  	
	qpool_ptr->queue_counter_sum		= 0.0;
	qpool_ptr->queue_weight_sum			= 0.0;
	qpool_ptr->queue_to_service 		= OMSC_NO_QUEUES_IN_SERVICE;

	/* If there are queues in this pool.... */
	if (qpool_ptr->queue_info_parray != OPC_NIL)
		{
		for (ith_queue = 0; ith_queue < qpool_ptr->attributes_ptr->no_queues; ith_queue ++)
			{
			updt_q_info_ptr = qpool_ptr->queue_info_parray [ith_queue];
			
			/* Initialize queue-local queue scheme variables and	*/
			/* update its parent pool's pool-wide qscheme variables.*/
			if (OMS_QSCHEME_VARS_INIT_FUNC (qpool_ptr->queue_processing_scheme) != OPC_NIL)
				(OMS_QSCHEME_VARS_INIT_FUNC (qpool_ptr->queue_processing_scheme)) 
					(updt_q_info_ptr, OPC_NIL);			

			/* Update drop policy run-time variables for this queue */
			if (OMS_DROP_POLICY_VARS_UPDATE_FUNC (qpool_ptr->qmgmt_info_ptr->arch_type) != OPC_NIL)
				(OMS_DROP_POLICY_VARS_UPDATE_FUNC (qpool_ptr->qmgmt_info_ptr->arch_type))
					(qpool_ptr->qmgmt_info_ptr, qpool_ptr, ith_queue, current_time);
			}
		}
	else if (qpool_ptr->queue_pool_parray != OPC_NIL)
		{
		/* If there are sub-pools in this pool .... */
		for (ith_pool = 0; ith_pool < qpool_ptr->attributes_ptr->no_queues; ith_pool ++)
			{
			ith_pool_ptr = qpool_ptr->queue_pool_parray [ith_pool];
			
			/* Intialize the pool-local queue scheme variables and	*/
			/* update its parent pool's pool-wide qscheme variables.*/
			if (OMS_QSCHEME_VARS_INIT_FUNC (qpool_ptr->queue_processing_scheme) != OPC_NIL)
				(OMS_QSCHEME_VARS_INIT_FUNC (qpool_ptr->queue_processing_scheme)) 
					(OPC_NIL, ith_pool_ptr);					
			
			/* Drill into this pool */
			oms_qm_initialize_all_pools (ith_pool_ptr, current_time);
			}
		}

	FOUT;
	}

OMSC_EXPORT void
oms_qm_pool_branch_update (OmsT_Qm_Queue_Info* qinfo_ptr, Packet* pkptr)
	{
	OmsT_Qm_Queue_Pool*		cur_pool_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool*		parent_pool_ptr = OPC_NIL;
	
	/** Function to update qscheme variables after dequeuing a	**/
	/** packet from the queue passed in as an argument. The		**/
	/** variables need to updated all along this branch of queue**/
	/** hierarchy until the root pool is reached.				**/
	FIN (oms_qm_pool_branch_update (qinfo_ptr, pkptr));

	/* Refr to pool from which packet has been dequeued */
	cur_pool_ptr = qinfo_ptr->parent_queue_pool_ptr;

	/* Remember the current queue in service */
	cur_pool_ptr->queue_to_service = qinfo_ptr->queue_index;
	
	/* Update the queue-local variables for this queue	*/
	/* and its parent pool's pool-wide variables.		*/
	if (OMS_QSCHEME_VARS_UPDATE_DEQ_FUNC (cur_pool_ptr->queue_processing_scheme) != OPC_NIL)
		(OMS_QSCHEME_VARS_UPDATE_DEQ_FUNC (cur_pool_ptr->queue_processing_scheme))
			(qinfo_ptr, OPC_NIL, pkptr);	
	
	/* For each higher level in the hierarchy, update 	*/
	/* the pool-local qscheme variables and their resp	*/
	/* -ective parent pool's pool-wide variables.		*/
	while (cur_pool_ptr->parent_queue_pool_ptr != OPC_NIL)
		{
		parent_pool_ptr = cur_pool_ptr->parent_queue_pool_ptr;

		/* Remember the current pool in service */		
		parent_pool_ptr->queue_to_service = 
			oms_qm_pool_index_get (cur_pool_ptr, parent_pool_ptr);
			
		if (OMS_QSCHEME_VARS_UPDATE_DEQ_FUNC (parent_pool_ptr->queue_processing_scheme) != OPC_NIL)
			(OMS_QSCHEME_VARS_UPDATE_DEQ_FUNC (parent_pool_ptr->queue_processing_scheme))
				(OPC_NIL, cur_pool_ptr, pkptr);
		
		/* Go higher in the queue pool hierarchy */
		cur_pool_ptr = parent_pool_ptr;		
		}
	
	FOUT;
	}

static int
oms_qm_pool_index_get (OmsT_Qm_Queue_Pool* cur_pool_ptr, 
	OmsT_Qm_Queue_Pool* parent_pool_ptr)
	{
	int					ith_pool;
	OmsT_Qm_Queue_Pool* ith_pool_ptr = OPC_NIL;
	
	/** Function to obtain the index (position) of cur_pool_ptr **/
	/** in its parent pool's array of pools.					**/
	FIN (oms_qm_pool_index_get (cur_pool_ptr, parent_pool_ptr));
	
	for (ith_pool = 0; ith_pool < parent_pool_ptr->attributes_ptr->no_queues;
		 ith_pool ++)
		{
		ith_pool_ptr = parent_pool_ptr->queue_pool_parray [ith_pool];
		
		if (ith_pool_ptr == cur_pool_ptr)
			FRET (ith_pool);
		}
	FRET (OMSC_NO_QUEUES_IN_SERVICE);
	}

OMSC_EXPORT void
oms_qm_visit_all_queues (OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Qm_Visited_Func visited_func, void* data_ptr, Boolean* break_cond_ptr)
	{
	int					ith_queue, ith_pool;	
	OmsT_Qm_Queue_Info* updt_q_info_ptr = OPC_NIL;	
	OmsT_Qm_Queue_Pool*	ith_pool_ptr = OPC_NIL;
   
	/** Function to visit all queues in an interface. It also drills into all	**/
	/** sub-pools, if any. For a given queue, the function (*proc) is called.	**/
	/** This recursive loop will break if break condition becomes true.			**/
	/** The search begins from the qpool_ptr passed into this function.			**/
	
	/** This function operates on bgutil-sensitive queues only.					**/
	FIN (oms_qm_visit_all_queues (qpool_ptr, proc, data_ptr));
	
	if (qpool_ptr->queue_info_parray != OPC_NIL)
		{
		for (ith_queue = 0; ith_queue < qpool_ptr->attributes_ptr->no_queues; ith_queue ++)
			{
			updt_q_info_ptr = qpool_ptr->queue_info_parray [ith_queue];
			
			if (!updt_q_info_ptr->bgutil_active)
				continue;
			
			visited_func(updt_q_info_ptr, data_ptr, break_cond_ptr);
			
			if ((break_cond_ptr != OPC_NIL) && (*break_cond_ptr == OPC_TRUE))
				break;
			}
		}
	else if (qpool_ptr->queue_pool_parray != OPC_NIL)
		{
		for (ith_pool = 0; ith_pool < qpool_ptr->attributes_ptr->no_queues; ith_pool ++)
			{
			ith_pool_ptr = qpool_ptr->queue_pool_parray [ith_pool];
			
			oms_qm_visit_all_queues (ith_pool_ptr, visited_func, data_ptr, break_cond_ptr);

			if ((break_cond_ptr != OPC_NIL) && (*break_cond_ptr == OPC_TRUE))
				break;			
			}
		}
	
	FOUT;
	}

static void
oms_qm_max_arrvl_rate_find (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* data_ptr, Boolean* PRG_ARG_UNUSED (break_cond_ptr))
	{
	double*		max_pps_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	
	/** This function is used to find the queue in an interface	**/
	/** with the highest aggregate arrival rate. 				**/
	
	/** This function will be called recursively for all queues	**/
	/** of an interface to find max_rate. The end result, can	**/
	/** be obtained from the data_ptr.							**/
	FIN (oms_qm_max_arrvl_rate_find (OmsT_Qm_Queue_Info* updt_q_info_ptr));
	
	max_pps_ptr = (double*) data_ptr;
	
	if (updt_q_info_ptr != OPC_NIL)
		{
		if (!updt_q_info_ptr->bgutil_active)
			FOUT;

		mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
		
		if (mu_sim_vars_ptr->bgutil_routed_state_ptr->table.total_packets_per_sec
				> *max_pps_ptr) 
			{
			*max_pps_ptr =
				mu_sim_vars_ptr->bgutil_routed_state_ptr->table.total_packets_per_sec;
			}

		FOUT;
		}	
	}

		
static void
oms_qm_convergence_stats_init (OmsT_Qm_Info* qm_info, double current_time)
	{
	char	str1 [255];	
	double	max_bgutil_pkts_per_sec = 0.0;
	
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	
	/** Initialize the variables required for mean and variance **/
	/** computation to achieve convergence.						**/
	FIN (oms_qm_convergence_stats_init (qm_info, current_time));

	/* Visit all queues in an interface to compare each others arrival rate */
	oms_qm_visit_all_queues (qm_info->child_queue_pool_ptr, 
		oms_qm_max_arrvl_rate_find, &max_bgutil_pkts_per_sec, OPC_NIL);

	/* Cache interface level mu_sim_info for fast reference */
	mu_sim_info_ptr = qm_info->mu_sim_info_ptr;
	
	/* Initialize sampling interval to 10 times the queue with min-interarrival time */
	if (max_bgutil_pkts_per_sec <= 0.0)
		mu_sim_info_ptr->cvg_sampling_intvl = OPC_DBL_INFINITY;
	else
		mu_sim_info_ptr->cvg_sampling_intvl = MU_SIM_NUM_PKTS_IN_TAU/max_bgutil_pkts_per_sec;
	
	/* Store the original sampling interval value. It will be used if we later */
	/* in the microsimulation we decide to reset the convergence parameters.   */
	mu_sim_info_ptr->orig_sampling_intvl = mu_sim_info_ptr->cvg_sampling_intvl;
	
	/* Initialize the next time when convergence statistics will be measured */
	mu_sim_info_ptr->next_stat_update_time = 
		mu_sim_info_ptr->q_tick + mu_sim_info_ptr->cvg_sampling_intvl;
	
	if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
		{
		fprintf (mu_sim_info_ptr->cvg_fptr, "\n**************************************************\n");
		fprintf (mu_sim_info_ptr->cvg_fptr, "Beginning a new micro-sim at %f\n", current_time);
		fprintf (mu_sim_info_ptr->cvg_fptr, "Start time [%f], Stop time [%f]\n", 
			mu_sim_info_ptr->q_tick, mu_sim_info_ptr->q_clock_time);
		
		if (mu_sim_info_ptr->cvg_sampling_intvl == OPC_DBL_INFINITY)
			sprintf (str1, "Infinity");
		else
			sprintf (str1, "%f", mu_sim_info_ptr->cvg_sampling_intvl);
		
		fprintf (mu_sim_info_ptr->cvg_fptr, 
			"Convergence sampling interval is %s and max arrival rate is %f pkts/sec\n",
				str1, max_bgutil_pkts_per_sec);	
		}
	
	/* Draw a random time between now and before next time when convergence	*/
	/* stats will be updated. If convergence is detected in this interval, 	*/
	/* the q_size at random_t will be used as the final q_size at the end 	*/
	/* of the micro-simulation interval. random_t is the same for all queues*/

	/* Compute a random_t when we should take a snapshot of all queues */
	mu_sim_info_ptr->random_t = oms_micro_sim_random_time_find (mu_sim_info_ptr->q_tick, 
		mu_sim_info_ptr->next_stat_update_time);
	
	/* Initialize convergence related variables (incl. random_t) in all queues */
	oms_qm_visit_all_queues (qm_info->child_queue_pool_ptr, 
		oms_qm_per_q_convergence_stats_init, OPC_NIL, OPC_NIL);
	
	if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
		fprintf (mu_sim_info_ptr->cvg_fptr, "\n");	
	
	FOUT;
	}

static void 
oms_qm_per_q_convergence_stats_init (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* PRG_ARG_UNUSED (data_ptr), Boolean* PRG_ARG_UNUSED (break_cond_ptr))
	{
	int		i, j;
	
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;

	FIN (oms_qm_per_q_convergence_stats_init (OmsT_Qm_Queue_Info* updt_q_info_ptr));

	/* Cache variables */
	mu_sim_info_ptr = updt_q_info_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->mu_sim_info_ptr;
	mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
	
	if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
		{		
		fprintf (mu_sim_info_ptr->cvg_fptr, "Queue size of q_id [%d] = [%f]\n", 
			updt_q_info_ptr->queue_index,
			oms_buffer_num_packets_get (updt_q_info_ptr->buffer_handle));
		}		

	/* Time increment whenever an action (enqueue,dequeue) occurs */
	mu_sim_vars_ptr->last_action_time = mu_sim_info_ptr->q_tick;
			
	/* Initialize the variables storing last three mean and std.deviation	*/
	/* values computed. First column of last row stores next row to be used	*/
	/* and second column of last row indicates if a particular queue has 	*/
	/* converged.              												*/
	for (i = 0; i < MAX_CGENCE_ROWS; i++)
		for (j = 0; j < MAX_CGENCE_COLS; j++)
			mu_sim_vars_ptr->convergence_stats [i][j] = 0.0;

	oms_qm_per_q_snapshot_data_init (updt_q_info_ptr, OPC_NIL, OPC_NIL);
	
	FOUT;
	}

OMSC_EXPORT void
oms_qm_per_q_snapshot_data_init (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* PRG_ARG_UNUSED (data_ptr), Boolean* PRG_ARG_UNUSED (break_cond_ptr))
	{
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;	
	
	FIN (oms_qm_per_q_snapshot_data_init (mu_sim_vars_ptr));
	
	if (!updt_q_info_ptr->bgutil_active)
		FOUT;
	
	mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
	
	/* random_Q_size is initialized to -1 to indicate that it is not measured yet. 	*/
	/* This will avoid overwriting. The variables (random (T*) and (N*) are re-		*/
	/* initialized, whenever a forwardfill is performed (after convergence is 		*/
	/* detected) and whenever convergence detection fails at a sampling interval.	*/
	mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL] = -1.0;		
	mu_sim_vars_ptr->convergence_stats [NUM_SNAPSHOTS_ROW][NUM_SNAPSHOTS_COL] = 0.0;
	
	if (mu_sim_vars_ptr->arrival_time_array != OPC_NIL)
		op_prg_mem_free (mu_sim_vars_ptr->arrival_time_array);
	mu_sim_vars_ptr->arrival_time_array = OPC_NIL;
	
	if (mu_sim_vars_ptr->vat_array != OPC_NIL)
		op_prg_mem_free (mu_sim_vars_ptr->vat_array);
	mu_sim_vars_ptr->vat_array = OPC_NIL;
	
	FOUT;	
	}
	

OMSC_EXPORT Compcode
oms_qm_convergence_check (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr, 
	double action_time, /* can be arrival or departure */ double q_size)				
	{
	double		delta_time = 0.0;
	double		weight_with_corr = 0.0;
	Compcode 	converge_status = OPC_COMPCODE_FAILURE;	
	Boolean		break_cond_flag = OPC_FALSE;
	Boolean		queue_with_three_data_points = OPC_FALSE;	
	
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;

	static Boolean	    cnvg_warning_printed = OPC_FALSE;
	
	/** Function to update mean and variance for q_size for every **/
	/** (2 * tau). Last three values will be used to check for    **/
	/** convergence.											  **/
	FIN (oms_qm_convergence_check (qm_info, q_info_ptr, action_time, q_size));

	/* If the tolerance is 0.0, convergence should not be detected  */
	/* There is no need to perform convergence related processing	*/ 
	if ((gbl_mean_value_tolerance == 0.0) && (gbl_std_dev_value_tolerance == 0.0))
		FRET (converge_status);
	
	/* Cache the mu_sim variables of action queue */
	mu_sim_vars_ptr = q_info_ptr->mu_sim_vars_ptr;
	
	/* Cache the mu_sim info of the entire interface */
	mu_sim_info_ptr = qm_info->mu_sim_info_ptr;
	
	/* Check if we are progressing forward in time */
	delta_time = action_time - mu_sim_vars_ptr->last_action_time;
	
	/* If action_time corresponds to the random_t, then update random_Q_size */
	/* Update the same, only if it is a negative number (initial value).	 */
	/* This random_t_snapshot need not be taken until atleast one queue has	 */
	/* been visited for MIN_CGENCE_STATS_REQD times.					 */
	if ((mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL] < 0.0) &&
		(mu_sim_vars_ptr->convergence_stats [NUM_SNAPSHOTS_ROW][NUM_SNAPSHOTS_COL] >= MIN_CGENCE_STATS_REQD) &&		
		(action_time >= mu_sim_info_ptr->random_t)) 
		{
		/* Loop through all the queues and take a snapshot  */
		/* of each one of the queues at time random_t.		*/
		oms_qm_visit_all_queues (qm_info->child_queue_pool_ptr, 
			oms_qm_random_t_snapshot, &action_time, OPC_NIL);		
		}
			
	/* If we have progressed beyond scheduled update time 		*/
	/* for the action queue, compute mean, std-dev of q_size	*/
	/* for all the queues in the interface buffer.				*/
	if ((action_time >= mu_sim_info_ptr->next_stat_update_time) &&
		(delta_time >= 0.0))
		{
		/* Weight with time correction when */
		/* stat update time is reached.     */
		weight_with_corr = mu_sim_info_ptr->next_stat_update_time - mu_sim_vars_ptr->last_action_time;
		
		/* Maintain the time, value for q_size  */
		/* accounting for time correction.		*/		
		oms_stat_weighted_sample_add (mu_sim_vars_ptr->qsize_stat_data_ptr, 
			q_size, weight_with_corr);
		
		/* Compute convergence parameters and update them for all queues */
		queue_with_three_data_points = 
			oms_qm_convergence_parameters_compute (qm_info, action_time);

		/* Remove the sample added for stat collection 	*/
		/* and add it later without time correction.	*/
		oms_stat_weighted_sample_delete (mu_sim_vars_ptr->qsize_stat_data_ptr,
			q_size, weight_with_corr);
			
		if (queue_with_three_data_points)
			{
			if (op_prg_odb_ltrace_active ("convergence"))
				op_prg_odb_print_major (
					"******* Sufficient data collected to check for convergence", OPC_NIL);
			
			/* Check if queue depths have converged in all queues 	*/
			/* only if atleast three values of mean/std.dev have	*/
			/* been collected for atleast one queue.			    */
			oms_qm_visit_all_queues (qm_info->child_queue_pool_ptr,
				oms_qm_convergence_check_core, &converge_status, &break_cond_flag);
			
			/* Stop the microsimulation if the convergence attempt limit is reached. */
            if ((gbl_cnvg_interval_incr_limit != CNVG_INTVL_UNLIMITED) && 
				(mu_sim_info_ptr->cvg_intvl_incr_count > gbl_cnvg_interval_incr_limit))
				{
				/* Convergence attempt limit has been reached. */
				/* Force convergence and system forwardfill.   */
				mu_sim_info_ptr->cnvg_flags = SET_Q_SIZE_CNVG_FORCED (mu_sim_info_ptr->cnvg_flags);
				converge_status = (Compcode) OPC_TRUE;
				
				if (!cnvg_warning_printed)
					{
					op_sim_message ("Microsimulation is not reaching a steady-state. Forcing convergence.",
						"Number of Attempts limit reached. See simulation log for more details.");
					
					/* Write a simulation log message. */
					oms_qm_nl_covergence_forced();
					
					/* Print this warning only once. */
					cnvg_warning_printed = OPC_TRUE;
					}
				}
			
			if (converge_status == OPC_COMPCODE_FAILURE)
				{
				/* Initialize snapshot data */
				oms_qm_visit_all_queues (qm_info->child_queue_pool_ptr,
					oms_qm_per_q_snapshot_data_init, OPC_NIL, OPC_NIL);

				/* Pick a random_t between this_update_time and next_update_time */
				qm_info->mu_sim_info_ptr->random_t = oms_micro_sim_random_time_find (
					qm_info->mu_sim_info_ptr->prev_stat_update_time, 
					qm_info->mu_sim_info_ptr->next_stat_update_time);
				}
			}
		}
	
	/* Collect data samples at action points after 	*/
	/* convergence check has been performed.		*/
	if (delta_time > 0.0)
		{
		/* Perform data collection */
		oms_stat_weighted_sample_add (mu_sim_vars_ptr->qsize_stat_data_ptr, 
			q_size, delta_time);		
	
		/* Update the statistic update time at every action point   */
		/* to be used in the next iteration.						*/
		mu_sim_vars_ptr->last_action_time = action_time;
		}

	FRET (converge_status);	
	}
		

static void
oms_qm_random_t_snapshot (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* action_time_ptr, Boolean* PRG_ARG_UNUSED (break_cond_ptr))
	{
	int 		pk_pos = 0;
	int			offset = 0;
	int			num_of_t_stored = 0;
	double		pkt_vat, pkt_arrvl_t;
	Packet*		pkptr = OPC_NIL;
	Ici*		oms_qm_ici_ptr = OPC_NIL;
	
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	
	/** Function to take a snapshot of individual queues at a	**/
	/** pre-determined time (random_t). Current queue size is	**/
	/** the main parameter of interest. Arrival times and 		**/
	/** virtual arrival times information are also stored for a	**/
	/** maximum of MU_SIM_STATE_RETENTION_LIMIT packets.		**/
	FIN (oms_qm_random_t_snapshot (<args>));
			
	if (!updt_q_info_ptr->bgutil_active)
		FOUT;

	mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
	
	/* --- Take a snapshot of the queue size --- */
	mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL] =
		oms_buffer_num_packets_get (updt_q_info_ptr->buffer_handle);

	/* Snapshot data (arrvl_time) is stored for the first MU_SIM_STAT_RET	*/
	/* -ENTION_LIMIT packets only. If there are more packets than the		*/
	/* limit, then store the data for the last packet in the queue.  		*/
	/* The arrival time and virtual arrival time for intermediate packets	*/
	/* will be computed by interpolation.					 				*/
	if (mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL] 
			<= MU_SIM_STATE_RETENTION_LIMIT)
		num_of_t_stored = mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL];
	else
		num_of_t_stored = MU_SIM_STATE_RETENTION_LIMIT + 1;

	/* Allocate memory to store the arrival	time and virtual arrival time of a packet. */
	if (num_of_t_stored > 0)
		mu_sim_vars_ptr->arrival_time_array =
			(double*) oms_micro_sim_snapshot_data_alloc (num_of_t_stored);
			
	
	if (updt_q_info_ptr->parent_queue_pool_ptr->queue_processing_scheme == OmsC_Qm_WFQ_Queuing)			
		{
		if (num_of_t_stored > 0)			
			mu_sim_vars_ptr->vat_array = 
				(double*) oms_micro_sim_snapshot_data_alloc (num_of_t_stored);			
		}
			
	for (pk_pos = 0; pk_pos < num_of_t_stored; pk_pos++)
		{
		if (pk_pos < MU_SIM_STATE_RETENTION_LIMIT)
			{
			/* Access the packet at the pk-pos in the queue */
			offset = 0;
			}
		else
			{
			/* This condition will be encountered only once*/
			/* if there are more than RETENTION_LIMIT pkts */

			/* Compute an offset to access the last packet */
			offset = (mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL] - pk_pos) - 1;
			}
	
		/* Access the packet from the specified location */
		pkptr = (Packet *) oms_buffer_access (
				updt_q_info_ptr->buffer_handle, pk_pos + offset, OPC_NIL);
							
		/* Get packet's ICI to obtain time information */
		oms_qm_ici_ptr = op_pk_ici_get (pkptr);
				
		/* Store packet's virtual arrival time */
		if (mu_sim_vars_ptr->vat_array != OPC_NIL)
			{
			op_ici_attr_get_dbl (oms_qm_ici_ptr, "virtual_arrival_time", &pkt_vat);			
			mu_sim_vars_ptr->vat_array [pk_pos] = pkt_vat;
			}

		op_ici_attr_get_dbl (oms_qm_ici_ptr, "arrival_time", &pkt_arrvl_t);		
		
		/* Store the difference between current time and packet arrival time */
		/* The differential between times stored is used in forwardfill.	 */
		mu_sim_vars_ptr->arrival_time_array [pk_pos] = *((double*) action_time_ptr) - pkt_arrvl_t;

		}
	
	FOUT;
	}
	
	
static Boolean
oms_qm_convergence_parameters_compute (OmsT_Qm_Info* qm_info, double action_time)
	{
	Boolean					queue_with_three_data_points = OPC_FALSE;
	
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	
	static Boolean          cnvg_warning_printed = OPC_FALSE;
	
	/** Function used to compute mean and standard deviations **/
	/** of all bgutil active queues. These values are computed**/
	/** for all queues in the system even if one queue reaches**/
	/** its stat update time. Stat update time increments in  **/
	/** exponential steps and is the same for all queues.	  **/
	FIN (oms_qm_convergence_parameters_compute (qm_info, action_time));

	/* If the tolerance is 0.0, convergence should not be detected  */
	/* There is no need to compute convergence related statistics	*/ 
	if ((gbl_mean_value_tolerance == 0.0) && (gbl_std_dev_value_tolerance == 0.0))
		FRET (OPC_FALSE);
	
	mu_sim_info_ptr = qm_info->mu_sim_info_ptr;
	
	/* Cache this time (TAU) when convergence stats are updated */
	mu_sim_info_ptr->prev_stat_update_time = mu_sim_info_ptr->next_stat_update_time;
	
	/* Increment the convergence sampling interval counter.  */
	mu_sim_info_ptr->cvg_intvl_incr_count ++;

	/* Warn the user if the sampling interval becomes too large. */
	if (!cnvg_warning_printed && (mu_sim_info_ptr->cvg_intvl_incr_count > MAX_INTVL_INCR) &&
		(gbl_cnvg_interval_incr_limit == CNVG_INTVL_UNLIMITED))
		{
		op_sim_message ("WARNING: Microsimulation is not reaching convergence.",
			"Queuing system may be unstable or overloaded.");
		op_sim_message("To avoid long simulation run time set the Queue Size Convergence",
			"to \"Always Tolerant\" in the Background Traffic Config utility node."); 
		
		/* Print this warning only once. */
		cnvg_warning_printed = OPC_TRUE;
		}
		
	/* Visit all queues and compute individual mean	*/
	/* queue size and queue size standard deviation.*/
	oms_qm_visit_all_queues (qm_info->child_queue_pool_ptr, 
		oms_qm_per_q_convergence_params_compute, &queue_with_three_data_points, OPC_NIL);

	/* Reset the convergence parameters in case of packet drops. Packet drops  */
	/* indicate that the system is overutilized and buffers are reaching their */ 
	/* limits. The system was in a transient state so far because buffers were */
	/* being filled up. Now, however, after buffers get full, the system can   */
	/* reach a steady state, because queue sizes will level off. Reseting the  */
	/* convergence parameters will rid us of the transient state data and thus */
	/* enable faster convergence detection.                                    */
	if (!CNVG_ALREADY_RESET (mu_sim_info_ptr->cnvg_flags) && PACKET_DROPPED (mu_sim_info_ptr->cnvg_flags) && 
		(mu_sim_info_ptr->cvg_intvl_incr_count > CNVG_RESET_LIMIT))
		{
		/* Reset the sampling interval and the interval increment counter. */
		mu_sim_info_ptr->cvg_sampling_intvl = mu_sim_info_ptr->orig_sampling_intvl;
		mu_sim_info_ptr->cvg_intvl_incr_count = 0;
		
		/* Reset the statistical data used for monitoring convergence. */
		oms_qm_visit_all_queues (qm_info->child_queue_pool_ptr, 
			oms_qm_per_q_convergence_params_reset, &queue_with_three_data_points, OPC_NIL);
		
		/* Make sure the convergence parameters reset  */
		/* does not happen again during this microsim. */
		mu_sim_info_ptr->cnvg_flags = SET_Q_SIZE_CNVG_RESET (mu_sim_info_ptr->cnvg_flags);
		}

	/* Find next statistic update time for next iteration. */
	mu_sim_info_ptr->next_stat_update_time += mu_sim_info_ptr->cvg_sampling_intvl;

	/* Update TAU - convergence detection sampling interval. */
	mu_sim_info_ptr->cvg_sampling_intvl *= 2.0;	

	/* Increase next_statistic_update_time even if updated,	*/
	/* but still less than current time. 					*/
	while (mu_sim_info_ptr->next_stat_update_time <= action_time)								
		{
		mu_sim_info_ptr->next_stat_update_time += mu_sim_info_ptr->cvg_sampling_intvl;
		mu_sim_info_ptr->cvg_sampling_intvl *= 2.0;				
		}
	
	FRET (queue_with_three_data_points);
	}

static void
oms_qm_per_q_convergence_params_compute (OmsT_Qm_Queue_Info* updt_q_info_ptr,
	void* q_with_three_data_points, Boolean* PRG_ARG_UNUSED (break_cond_ptr))
	{
	double	q_size_mean, q_size_var;
	int		row_num = 0;
#ifndef	OPD_NO_DEBUG
	char	msg1 [128], msg2 [128];
#endif	
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	
	FIN (oms_qm_per_q_convergence_params_compute (updt_q_info_ptr));
				
	if (!updt_q_info_ptr->bgutil_active)
		{
		FOUT;
		}

	mu_sim_info_ptr = updt_q_info_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->mu_sim_info_ptr;		
	mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
	
	/* Compute the mean queue size */
	q_size_mean = oms_stat_weighted_average_obtain (mu_sim_vars_ptr->qsize_stat_data_ptr);		
		
	if (q_size_mean == OPC_DBL_INVALID)
		q_size_mean = 0.0;
		
	/* Update random_Q_size with mean queue size if it was not updated within	*/
	/* a sampling interval. Update the same, only if it is a negative number 	*/
	/* (initial value). Moreover, perform this update only if we are in a iter	*/
	/* -ration greater than or equal to minimum convergence snapshots required.	*/
	if ((mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL] < 0.0) &&
		(mu_sim_vars_ptr->convergence_stats [NUM_SNAPSHOTS_ROW][NUM_SNAPSHOTS_COL] >= MIN_CGENCE_STATS_REQD))
		mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL] = ceil (q_size_mean);	
		
	/* Compute the variance in queue size */
	q_size_var  = oms_stat_weighted_variance_obtain (mu_sim_vars_ptr->qsize_stat_data_ptr);		
		
	if (q_size_var == OPC_DBL_INVALID)
		q_size_var = 0.0;

	/* Find the row to be used for storing mean/std_dev */
	row_num  = (int) mu_sim_vars_ptr->convergence_stats [NUM_SNAPSHOTS_ROW][NUM_SNAPSHOTS_COL] 
		% MAX_CGENCE_STATS_REQD;

	/* Store the mean and std_dev */
	mu_sim_vars_ptr->convergence_stats [row_num][0] = q_size_mean;
	mu_sim_vars_ptr->convergence_stats [row_num][1] = pow (q_size_var, 0.5);		

	if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
		{
		fprintf (mu_sim_info_ptr->cvg_fptr, "TAU reached at %f\n", 
			mu_sim_info_ptr->prev_stat_update_time);
		fprintf (mu_sim_info_ptr->cvg_fptr, "%d, %f, %f\n", updt_q_info_ptr->queue_index, 
			q_size_mean, mu_sim_vars_ptr->convergence_stats [row_num][1]);
		}
	
#ifndef	OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("convergence"))
		{
		sprintf (msg1, "TAU reached at %f", mu_sim_info_ptr->prev_stat_update_time);
		sprintf (msg2, "%d, %f, %f", updt_q_info_ptr->queue_index, 
			q_size_mean, mu_sim_vars_ptr->convergence_stats [row_num][1]);
		
		op_prg_odb_print_major (msg1, msg2, OPC_NIL);
		}
#endif
	
	/* Increment number of iterations counter for 	*/
	/* computing mean/std.dev of this queue.		*/
	mu_sim_vars_ptr->convergence_stats [NUM_SNAPSHOTS_ROW][NUM_SNAPSHOTS_COL] ++;

	/* Set the flag even if one queue has sufficient data points	*/
	if (mu_sim_vars_ptr->convergence_stats [NUM_SNAPSHOTS_ROW][NUM_SNAPSHOTS_COL] >= MAX_CGENCE_STATS_REQD)
		*((Boolean*) q_with_three_data_points) = OPC_TRUE;
		
	FOUT;
	}


static void
oms_qm_per_q_convergence_params_reset (OmsT_Qm_Queue_Info* updt_q_info_ptr,
	void* q_with_three_data_points, Boolean* PRG_ARG_UNUSED (break_cond_ptr))
	{
#ifndef	OPD_NO_DEBUG
	char	msg1 [128];
#endif	
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	
	FIN (oms_qm_per_q_convergence_params_reset (updt_q_info_ptr));
				
	if (!updt_q_info_ptr->bgutil_active)
		{
		FOUT;
		}

	mu_sim_info_ptr = updt_q_info_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->mu_sim_info_ptr;		
	mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
	
	/* Reset the convergence data parameters. */
	oms_stat_data_init (mu_sim_vars_ptr->qsize_stat_data_ptr);
	
	if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
		{
		fprintf (mu_sim_info_ptr->cvg_fptr, 
			"Reseting convergence parameters in queue %d at %f\n", 
			updt_q_info_ptr->queue_index, mu_sim_info_ptr->prev_stat_update_time);
		}
	
#ifndef	OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("convergence"))
		{
		sprintf (msg1, "Reseting convergence parameters in queue %d at %f\n", 
			updt_q_info_ptr->queue_index, mu_sim_info_ptr->prev_stat_update_time);
			
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
#endif
	
	/* Reset the flag. 	*/
	*((Boolean*) q_with_three_data_points) = OPC_FALSE;
		
	FOUT;
	}

static void
oms_qm_convergence_check_core (OmsT_Qm_Queue_Info* updt_q_info_ptr,
	void* converge_status_ptr, Boolean* break_cond_ptr)
	{
	int			row_num = 0;
	double		accm_mu = 0.0, accm_sigma = 0.0;
	double		mean_of_mean = 0.0, mean_of_std_dev = 0.0;
	double		dist_from_mean_of_mean = 0.0;
	double		dist_from_mean_of_std_dev = 0.0;
	Boolean		cgence_debug_active = OPC_FALSE;
	Compcode*	status_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	
	/** Function to check if the queue sizes have converged **/
	FIN (oms_qm_convergence_check_core (qm_info, queue_with_three_data_points));
	
  	status_ptr 	= (Compcode*) converge_status_ptr;
	cgence_debug_active = op_prg_odb_ltrace_active ("convergence");
	
	/* If the tolerance is 0.0, convergence should not be detected  */
	/* There is no need to compute convergence related statistics	*/ 
	if ((gbl_mean_value_tolerance == 0.0) && (gbl_std_dev_value_tolerance == 0.0))
		{
		*status_ptr 	= OPC_COMPCODE_FAILURE;
		*break_cond_ptr = OPC_TRUE;
		
		if (cgence_debug_active)
			op_prg_odb_print_major ("Tolerance set to 0.0", OPC_NIL);
		
		FOUT;
		}

	if ((gbl_mean_value_tolerance == 1.0) && (gbl_std_dev_value_tolerance == 1.0))
		{
		/* Assuming all queues have conerged */
		*status_ptr 	= OPC_COMPCODE_SUCCESS;
		*break_cond_ptr = OPC_TRUE;

		if (cgence_debug_active)
			op_prg_odb_print_major ("Tolerance set to: Always Tolerant", OPC_NIL);
		
		FOUT;
		}
			
	mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
			
	row_num = 0;
	accm_mu = accm_sigma = 0.0;	
		
	while (row_num < 3)
		{
		accm_mu 	+= mu_sim_vars_ptr->convergence_stats [row_num][0];
		accm_sigma 	+= mu_sim_vars_ptr->convergence_stats [row_num][1];

		row_num ++;			
		}
		
	if (accm_mu == 0.0)
		{
		/* If the total of all means is a zero	*/
		/* convergence is reached. Check other	*/
		/* queues in the system.				*/
		*status_ptr 	= OPC_COMPCODE_SUCCESS;
		*break_cond_ptr = OPC_FALSE;

		if (cgence_debug_active)
			op_prg_odb_print_major ("Converged as mean queue sizes are ZERO", OPC_NIL);
		
		FOUT;
		}
		
	mean_of_mean     = accm_mu / 3.0;
	mean_of_std_dev  = accm_sigma / 3.0;
		
	row_num = 0;
	accm_mu = accm_sigma = 0.0;
		
	while (row_num < 3)
		{			
		accm_mu += pow (mu_sim_vars_ptr->convergence_stats [row_num][0] - mean_of_mean, 2.0);
		accm_sigma += pow (mu_sim_vars_ptr->convergence_stats [row_num][1] - mean_of_std_dev, 2.0);
			
		row_num ++;			
		}		

	dist_from_mean_of_mean 		= pow (accm_mu, 0.5) / 3.0;
	dist_from_mean_of_std_dev 	= pow (accm_sigma, 0.5) / 3.0;
				 
	if ((dist_from_mean_of_mean < gbl_mean_value_tolerance * mean_of_mean) &&
		(dist_from_mean_of_std_dev < gbl_std_dev_value_tolerance * mean_of_std_dev))
		{
		/* This queue has converged */
		/* Continue the loop to check if all queues */
		/* in this interface buffer have converged. */
		*status_ptr 	= OPC_COMPCODE_SUCCESS;
		*break_cond_ptr = OPC_FALSE;

		if (cgence_debug_active)
			op_prg_odb_print_major ("Convergence SUCCEEDED", OPC_NIL);
		
		}
	else
		{
		/* Atleast one queue did not converge */		
		*status_ptr 		= OPC_COMPCODE_FAILURE;
		*break_cond_ptr 	= OPC_TRUE;
		
		if (cgence_debug_active)
			op_prg_odb_print_major ("Convergence FAILED as means/dev are beyond tolerance", OPC_NIL);
		
		}
	
	/* Return the status of convergence detection */
	FOUT;
	}


static void
oms_qm_nl_covergence_forced	(void)
	{
	Log_Handle       oms_qm_musim_loghndl;
	static Boolean   loghndl_initialized = OPC_FALSE;
	
	/** Informs the user that the "Number of Attempts"   **/
	/** limit is reached and the microsimulation  will  **/
	/** be stopped even though the system may not have  **/
	/** reached a steady-state (forced convergence).    **/
	FIN (oms_qm_nl_covergence_forced (void));

	/* Initialize the log handle. */
	if (loghndl_initialized == OPC_FALSE)
		{
		oms_qm_musim_loghndl = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Queue Management",
			"Microsimulation", 1);
		
		loghndl_initialized = OPC_TRUE;
		}
	
	op_prg_log_entry_write (
			oms_qm_musim_loghndl,
			"WARNING:\n"
			" Micro-simulation is not reaching a steady-state.\n"
			" Number of Attempts limit reached.\n" 
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" The queuing system may be overutilized or unstable.\n"	
			"\n"	
			"ACTION:\n"
			" Forcing convergence and stopping the micro-simulation.\n"
			"\n"
			"SUGGESTIONS: \n" 
			" Use the \"Queue Size Convergence Parameters\" compound\n"
			" attribute in the Background Traffic Config utility node\n"
			" to configure the desired balance between simulation speed\n"
			" and accuracy (the Background Traffic Config utility node\n"
			" can be found in the \"utilities\" palette).\n"
			"\n"
			" To reduce the simulation run time while sacrificing\n"
			" accuracy set the \"Queue Size Convergence Parameters\"\n"    
			" to \"Always Tolerant\" or change the value of \"Queue\n" 
			" Size Convergence Parameters -> Number of Attempts\" to\n"
			" \"Minimum(3)\".\n"	
			"\n"
			" To achieve higher accuracy at the expense of longer\n"
			" simulation run times increase the value of the \"Queue\n" 
			" Size Convergence Parameters -> Number of Attempts\". To\n" 
			" disable forced convergence set the value to \"Unlimited\".\n"
			"\n"
			
			"\n"	
		    "This warning will not be repeated again.\n");
	FOUT;
	}

OMSC_EXPORT void
oms_qm_nl_static_bgutil_queue_not_found (void)
	{
	Log_Handle       oms_qm_bgutil_loghndl;
	static Boolean   loghndl_initialized = OPC_FALSE;
	
	/** Description of the condition flagged by this    **/
	/** notification log message.                       **/
	FIN (oms_qm_nl_static_bgutil_queue_not_found (void));

	/* Initialize the log handle. */
	if (loghndl_initialized == OPC_FALSE)
		{
		oms_qm_bgutil_loghndl = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "Queue Management",
			"Background Traffic", 1);
		
		loghndl_initialized = OPC_TRUE;
		}
	
	op_prg_log_entry_write (
			oms_qm_bgutil_loghndl,
			"WARNING:\n"
			" Cannot assign link static Background Load\n"
			" to any of the existing higher layer queues.\n" 
			" The Background Load will not be propagated\n"
			" to the higher layer (IP/ATM) and thus will\n"
			" not affect queuing at the higher layer. \n" 	
			" The Background Load configured on the link\n"	
			" should be assigned to the default queue in\n"
			" case of IP queueing, or UBR queue in case\n"
			" of ATM. No such queue found.\n" 	
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1.IP \n"	
			"     No default queue configured.\n"	
			" 2.ATM\n"
			"     a) No UBR queue configured.\n"
			"     b) Per-VC queueing queuing is used.\n" 	
			"\n"	
			"SUGGESTIONS: \n" 
			" 1.IP\n"
			"     Check the default queue configuration\n"
			"     for the configured QoS profile.\n"	
			" 2.ATM\n"
			"     a) Add a UBR queue in the ATM\n"
			"        port configuration.\n" 
			"     a) Disable Per-VC queuing.\n");
	
	FOUT;
	}


static void
oms_qm_end_of_sim_stats_write (void* qpool_ptr1, int q_id)
	{
	OmsT_Qm_Queue_Info* q_info_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool* qpool_ptr;
	
	/* Function to update statistics at the end of a simulation.*/
	/* Micro simulation will be performed in the interval when	*/
	/* last tracer packet arrived to end_of_sim time. 			*/
	FIN (oms_qm_end_of_sim_stats_write (OmsT_Qm_Info*, int));
	
	qpool_ptr = (OmsT_Qm_Queue_Pool*) qpool_ptr1;
	
	q_info_ptr = qpool_ptr->queue_info_parray [q_id];
	
	oms_qm_mu_sim_perform_from_enq (OPC_NIL, qpool_ptr->qmgmt_info_ptr,
		q_info_ptr, op_sim_time (), q_id, OPC_FALSE);
	
	FOUT;

	}

OMSC_EXPORT Boolean
oms_qm_is_trace_for_interface_active (int interface_index, const char* trace_string)
	{	
	Boolean return_value;
	char    actual_trace_string [256];
	
	/** This function takes in a trace string and the interface active and **/
	/** checks if the trace is active for this interface                   **/
	FIN (oms_qm_is_trace_for_interface_active (int interface_index));

	/* Get the actual trace string */
	sprintf (actual_trace_string, "%s_%d", trace_string, interface_index);
		
	return_value = op_prg_odb_ltrace_active (actual_trace_string);
	
	FRET (return_value);
	}


/**** OMS_QM support procedures used by its clients for queue-setup *****/

OMSC_EXPORT OmsT_Qm_Attributes*
oms_qm_support_attributes_mem_alloc (void)
	{
	static Pmohandle 		qos_attribs_pmh = OPC_PMO_INVALID;	
	OmsT_Qm_Attributes* 	qos_attribs_ptr = OPC_NIL;

	/** Function to allocate memory for IP-QoS Attributes */
	FIN (oms_qm_support_attributes_mem_alloc (void));
	
	/* Define a memory pool for IP Qos Attributes */
	if (qos_attribs_pmh == OPC_PMO_INVALID)
		{
		qos_attribs_pmh = 
			op_prg_pmo_define ("QoS Attributes", sizeof (OmsT_Qm_Attributes), 10);
		
		if (qos_attribs_pmh == OPC_PMO_INVALID)
			op_sim_end ("OMS QM Support :",
				"Unable to define pool memory for QoS attributes", "", "");
		}
	
	/* Allocate memory out of the defined memory pool */
	qos_attribs_ptr = (OmsT_Qm_Attributes*) op_prg_pmo_alloc (qos_attribs_pmh);
	
	if (qos_attribs_ptr == OPC_NIL)
		op_sim_end ("OMS QM Support :", 
			"Unable to allocate memory for QoS attributes", "", "");
	
	/* Initialize the members */
	qos_attribs_ptr->pool_type = OMSC_UNASSIGNED;
	qos_attribs_ptr->no_queues = 0;
	qos_attribs_ptr->default_queue = OMSC_UNASSIGNED;
	qos_attribs_ptr->max_total_no_buf_pkts = 0;
	qos_attribs_ptr->priority_mapping = OPC_NIL;
	qos_attribs_ptr->queue_configuration = OPC_NIL;
	op_prg_list_init (&qos_attribs_ptr->classification_list);
	
	FRET (qos_attribs_ptr);
	}


OMSC_EXPORT char*
oms_qm_support_string_mem_alloc (const char* name)
	{
	static Pmohandle	qos_string_64_pmh = OPC_PMO_INVALID;
	char*				new_string = OPC_NIL;
	
	/** Function to allocate memory for a string **/
	FIN (oms_qm_support_string_mem_alloc (const char* name));
	
	if (qos_string_64_pmh == OPC_PMO_INVALID)
		{
		qos_string_64_pmh = op_prg_pmo_define ("QoS String (64 char)", 
			sizeof (char) * 64,  10);
		
		if (qos_string_64_pmh == OPC_PMO_INVALID)
			op_sim_end ("OMS QM Support :",
				"Unable to define pool memory for string of 64 chars", "","");
		}
	
	/* Use memory pool if the string length is less than 65 **/
	if ((strlen (name) + 1) < 65)
		{
		new_string = (char *) op_prg_pmo_alloc (qos_string_64_pmh);
		}
	else
		{
		new_string = (char*) op_prg_mem_alloc (sizeof (char) * (strlen (name) + 1));
		}
	
	if (new_string == OPC_NIL)
		op_sim_end ("OMS QM Support :",
			"Unable to allocate memory for a string of 64 chars", "", "");
	
	FRET (new_string);
	}
		
OMSC_EXPORT OmsT_Qm_Queue_Pool*
oms_qm_support_queue_pool_mem_alloc (void)
	{
	static Pmohandle	q_pool_pmh = OPC_PMO_INVALID;
	OmsT_Qm_Queue_Pool 	*queue_pool_ptr = OPC_NIL;
	
	FIN (oms_qm_support_queue_pool_mem_alloc (void));
	
	/* Define memory pool for queue pool */
	if (q_pool_pmh == OPC_PMO_INVALID)
		{
		q_pool_pmh = op_prg_pmo_define ("OMS QM Support (q_pool)", 
			sizeof (OmsT_Qm_Queue_Pool), 10);
	
		if (q_pool_pmh == OPC_PMO_INVALID)
			op_sim_end ("OMS_QM :", "Unable to define queue pool", "","");
		}
	
	/* Allocate memory */
	queue_pool_ptr = (OmsT_Qm_Queue_Pool *) op_prg_pmo_alloc (q_pool_pmh);
	
	if (queue_pool_ptr == OPC_NIL)
		op_sim_end ("OMS QM Support :", "Unable to allocate memory for queue pool", "", "");
	
	/* Initialize structure */
	queue_pool_ptr->parent_queue_pool_ptr 	= OPC_NIL;
	queue_pool_ptr->queue_info_parray 		= OPC_NIL;
	queue_pool_ptr->queue_pool_parray 		= OPC_NIL;
	queue_pool_ptr->attributes_ptr 			= OPC_NIL;
	queue_pool_ptr->queue_processing_scheme = OmsC_Qm_No_Queuing;
	queue_pool_ptr->buffer_pool_handle 		= OPC_NIL;
	queue_pool_ptr->qscheme_vars_ptr 		= OPC_NIL;
	queue_pool_ptr->queue_to_service 		= OMSC_UNASSIGNED;       
	queue_pool_ptr->qmgmt_info_ptr			= OPC_NIL;	
    queue_pool_ptr->total_weight           	= 0.0;
	queue_pool_ptr->last_real_time			= 0.0;         
	queue_pool_ptr->last_virtual_time		= 0.0;      
	queue_pool_ptr->total_active_weight		= 0;    
	queue_pool_ptr->cq_current_byte_count	= 0;  
	queue_pool_ptr->queue_counter_sum		= 0.0;
	queue_pool_ptr->queue_weight_sum		= 0.0;

	FRET (queue_pool_ptr);
	}


OMSC_EXPORT void
oms_qm_support_qpool_array_create (OmsT_Qm_Queue_Pool* qpool_ptr, int num_pools)
    {
    FIN (oms_qm_support_qpool_array_create (qpool_ptr, num_pools));

    qpool_ptr->queue_pool_parray = (OmsT_Qm_Queue_Pool **)
        op_prg_mem_alloc (sizeof (OmsT_Qm_Queue_Pool *) * num_pools);

    FOUT;
    }


OMSC_EXPORT void
oms_qm_support_queues_create (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool *queue_pool_ptr, 
	int num_queues, OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v)
	{
	int						q_index;
	double					q_size_in_packets = 0.0;
	OmsT_Qm_Queue_Info**	qinfo_parray = OPC_NIL;
	
	/** Allocates and initializes the array of queues inside a queue pool **/
	FIN (oms_qm_support_queues_create (queue_pool_ptr, num_queues));

	qinfo_parray = (OmsT_Qm_Queue_Info **) 
		op_prg_mem_alloc (num_queues * sizeof (OmsT_Qm_Queue_Info*));

	/* Ends the simulation if the allocation fails.	*/
	if (qinfo_parray == OPC_NIL)
		{
		op_sim_end ("Unable to allocate memory for the queues.", "", "", "");
		}

	/* Initialize the queues after allocating the same */
	for (q_index = 0; q_index < num_queues; ++q_index)
		{
		(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (queue_pool_ptr, 
			OmsC_Qm_Max_Size, q_index, &q_size_in_packets);
		
		qinfo_parray [q_index] = oms_qm_support_queue_info_create (
			queue_pool_ptr->buffer_pool_handle, q_size_in_packets, elements_factor_proc_v);  
		
		/* Store reference to parent pool */
		qinfo_parray [q_index]->parent_queue_pool_ptr = queue_pool_ptr;
		qinfo_parray [q_index]->queue_index = q_index;
		
		/* Create memory to store queue scheme specific variables */
		if (OMS_QSCHEME_VARS_CREATE_FUNC (queue_pool_ptr->queue_processing_scheme) != OPC_NIL)
			(OMS_QSCHEME_VARS_CREATE_FUNC (queue_pool_ptr->queue_processing_scheme))
				(qinfo_parray [q_index], OPC_NIL);
		
		/* Create memory to store drop policy specific run-time	*/
		/* variables if the drop-policy is enabled.				*/				
		if (OMS_DROP_POLICY_VARS_CREATE_FUNC (qm_info->arch_type) != OPC_NIL)
			(OMS_DROP_POLICY_VARS_CREATE_FUNC (qm_info->arch_type))
				(queue_pool_ptr, qinfo_parray [q_index], q_index);
		}

	/* Store the reference to array of queue info created */
	queue_pool_ptr->queue_info_parray = qinfo_parray;
	
	FOUT;
	}

OMSC_EXPORT OmsT_Qm_Queue_Info *
oms_qm_support_queue_info_create (OmsT_Buffer_Pool_Handle pool_handle,
	double PRG_ARG_UNUSED(q_size_in_packets), OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v)
	{
	OmsT_Qm_Queue_Info *	qinfo_ptr;
	OmsT_Buffer_Create		status;
	static Pmohandle 		qinfo_pmh = OPC_PMO_INVALID;
	
	/** Function to allocate and initialize queue info memory **/
	FIN (oms_qm_support_queue_info_create (pool_handle, q_config_ptr));

	/* Define pool memory */
	if (qinfo_pmh == OPC_PMO_INVALID)
		{
		qinfo_pmh = op_prg_pmo_define ("OMS_QM (queue_info)", 
			sizeof (OmsT_Qm_Queue_Info), 20);
		
		if (qinfo_pmh == OPC_PMO_INVALID)
			op_sim_end ("OMS_QM :", "Unable to define pool for queue_info", "", "");
		}
	
	/* Allocate memory for queue information from pool */
	qinfo_ptr = (OmsT_Qm_Queue_Info *) op_prg_pmo_alloc (qinfo_pmh);

	if (qinfo_ptr == OPC_NIL)
		op_sim_end ("OMS_QM", "Unable to allocate memory for queue info.", "", "");

	
	/* Create a buffer to store the packets 		 	*/
	/* Store the queue configuration with the buffer 	*/
	/* for possible access during buffer callbacks	 	*/
	/* Note that the max_size entry in the queue	 	*/
	/* configuration only applies during congestion	 	*/
	/* It is taken into account in the insertion proc	*/
	/* Initially, no statistic associated with buffer	*/
	/* The appropriate statistics will be added 	 	*/
	/* later on.										*/
	qinfo_ptr->buffer_handle = oms_buffer_create (pool_handle,
		OmsC_Buffer_Parent_Limit, OmsC_Buffer_Parent_Limit,
		(OmsT_Buffer_Insertion_Criteria_Proc) OPC_NIL, OPC_NIL, 
		"Interface Buffer", OPC_NIL, &status, elements_factor_proc_v);
	
	if (status != OmsC_Buffer_Create_Success)
		op_sim_end ("OMS_QM :",	"Unable to allocate interface buffer", "", "");

	/* Initialize queue_info members */
	qinfo_ptr->queue_index = OMSC_UNASSIGNED;
	qinfo_ptr->drop_policy_vars_ptr = OPC_NIL;
	qinfo_ptr->qscheme_vars_ptr = OPC_NIL;
	qinfo_ptr->qdelay_stat_data_ptr = OPC_NIL;
	qinfo_ptr->queue_to_delete = OPC_FALSE;
	qinfo_ptr->stats_regd = OPC_FALSE;
	qinfo_ptr->bgutil_active = OPC_FALSE;
	qinfo_ptr->mu_sim_vars_ptr = OPC_NIL;
	qinfo_ptr->parent_queue_pool_ptr = OPC_NIL;

	
	FRET (qinfo_ptr);
	}

OMSC_EXPORT void
oms_qm_support_queue_add (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v)
	{
	OmsT_Qm_Queue_Info **	new_array;
	OmsT_Qm_Attributes *	attr_ptr;
	int			num_queues;
	double		q_size_in_packets = 0.0;
	
	/** Add a new queue at the end of the existing array **/
	FIN (oms_qm_support_queue_add (qm_info));

	attr_ptr = qpool_ptr->attributes_ptr;
	num_queues = attr_ptr->no_queues;
	
	new_array = (OmsT_Qm_Queue_Info **) 
		op_prg_mem_alloc ((num_queues + 1) * sizeof (OmsT_Qm_Queue_Info*));

	/* Ends the simulation if the allocation fails.	*/
	if (new_array == OPC_NIL)
		{
		oms_qm_error ("Unable to allocate memory for a new queues.", "");
		}

	if (num_queues > 0)
		{
		/* Copy over the original pointers */
		op_prg_mem_copy (qpool_ptr->queue_info_parray, new_array,
			num_queues * sizeof (OmsT_Qm_Queue_Info *));
		
		op_prg_mem_free (qpool_ptr->queue_info_parray);
		}

	/* Get the size of the queue configured */
	(OMS_ATTRIBUTE_GET_FUNC (qm_info->arch_type)) (qpool_ptr, 
		OmsC_Qm_Max_Size, num_queues, &q_size_in_packets);
	
	/* Initialize new queue info; num_queues is the new queue index */	
	new_array [num_queues] = oms_qm_support_queue_info_create (
		qpool_ptr->buffer_pool_handle, q_size_in_packets, elements_factor_proc_v);

	/* Store reference to parent pool */
	new_array [num_queues]->parent_queue_pool_ptr = qpool_ptr;
	new_array [num_queues]->queue_index = num_queues;
	
	/* Create memory to store queue scheme specific variables */
	if (OMS_QSCHEME_VARS_CREATE_FUNC (qpool_ptr->queue_processing_scheme) != OPC_NIL)
		(OMS_QSCHEME_VARS_CREATE_FUNC (qpool_ptr->queue_processing_scheme))
			(new_array [num_queues], OPC_NIL);
		
	/* Create memory to store drop policy specific run-time	*/
	/* variables if the drop-policy is enabled.				*/				
	if (OMS_DROP_POLICY_VARS_CREATE_FUNC (qm_info->arch_type) != OPC_NIL)
		(OMS_DROP_POLICY_VARS_CREATE_FUNC (qm_info->arch_type))
			(qpool_ptr, new_array [num_queues], num_queues);
	
	/* get rid of old array and switch to new one */
	qpool_ptr->queue_info_parray = new_array;
	
	attr_ptr->no_queues++;

	FOUT;

	}

OMSC_EXPORT void
oms_qm_support_queue_remove (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, int qindex)
	{
	int		num_queues;
	int		q, shift;

	OmsT_Qm_Queue_Info*		qinfo_ptr = OPC_NIL;
	OmsT_Qm_Queue_Info**	new_array = OPC_NIL;
	OmsT_Qm_Attributes*		attribs_ptr = OPC_NIL;
	

	/** Remove the index'th queue from the array **/
	FIN (oms_qm_support_queue_remove (qm_info, index));

	attribs_ptr = qpool_ptr->attributes_ptr;
	num_queues 	= attribs_ptr->no_queues;
	
	if (num_queues > 1)
		{
		new_array = (OmsT_Qm_Queue_Info **) 
			op_prg_mem_alloc ((num_queues - 1) * sizeof (OmsT_Qm_Queue_Info*));

		/* Ends the simulation if the allocation fails.	*/
		if (new_array == OPC_NIL)
			{
			oms_qm_error ("Unable to allocate memory for smaller queue set.","");
			}

		/* Copy over the original pointers, destroying the unwanted one */
		for (q = 0, shift = 0; q < num_queues; ++q)
			{
			if (q == qindex)
				{
				/* Queue to remove */
				qinfo_ptr = qpool_ptr->queue_info_parray [q];
				oms_buffer_destroy (qinfo_ptr->buffer_handle);
				
				if ((qinfo_ptr->drop_policy_vars_ptr != OPC_NIL) &&
					(OMS_DROP_POLICY_VARS_DELETE_FUNC (qm_info->arch_type) != OPC_NIL))
					(OMS_DROP_POLICY_VARS_DELETE_FUNC (qm_info->arch_type)) (qinfo_ptr);
				
			   	if (OMS_QSCHEME_VARS_DELETE_FUNC(qpool_ptr->queue_processing_scheme) != OPC_NIL)
					(OMS_QSCHEME_VARS_DELETE_FUNC(qpool_ptr->queue_processing_scheme))
						(qinfo_ptr, OPC_NIL);
				
				op_prg_mem_free (qinfo_ptr);

				/* Later pointers are shifting one place back */
				shift = 1;
				}
			else
				{
				/* When sliding a queue in the array,	*/
				/* also adjust its queue_index.			*/
				qinfo_ptr = qpool_ptr->queue_info_parray [q];
				qinfo_ptr->queue_index = qinfo_ptr->queue_index - shift;
				new_array [q-shift] = qpool_ptr->queue_info_parray [q];
				}
			
			} /* end of for loop */
		
		} /* if num_queues > 1 */
	else
		{
		new_array = OPC_NIL;
		}

	/* switch to new array */
	qpool_ptr->queue_info_parray = new_array;
	attribs_ptr->no_queues--;

	FOUT;
	}
	
	
OMSC_EXPORT void
oms_qm_static_bgutil_update (void * data_ptr, int q_id)
	{
	Packet*                    tmp_pkptr; 
	double                     expiration_time = OPC_DBL_INFINITY; 
	double                     current_time; 
	double                     interval_end_time;
	OmsT_Qm_Queue_Info*        q_info_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool*        qpool_ptr;
	
	/* This function updates the static flow entry representing link load */
	/* in the bgutil routed state. It also forces a microsimulation  that */
	/* updates relevant statistics in the interval from the last micro-   */
	/* simulation end time to current time. 	 		                  */
	FIN (oms_qm_static_bgutil_update (void * data_ptr, int q_id));
	
	qpool_ptr = (OmsT_Qm_Queue_Pool *)  data_ptr;       
	
	/* Create a dummy packet. */
	tmp_pkptr = op_pk_create(1);
	
	/* Mark this packet with a special microsim flag */
	op_pk_encap_flag_set (tmp_pkptr, OMSC_MICRO_SIM_PACKET_MARKER);
	
	/* Obtain the current simulation time. */
	current_time = op_sim_time();
	
	/* Get thge queue information. */
	q_info_ptr = qpool_ptr->queue_info_parray [q_id];
	
	/* Force a microsimulation to write statistics upto the current time. */
	oms_qm_mu_sim_perform_from_enq (tmp_pkptr, qpool_ptr->qmgmt_info_ptr,
		q_info_ptr, current_time, q_id, OPC_FALSE);	
	
	/* Destroy the dummy packet. */
	op_pk_destroy (tmp_pkptr);
	
	if (q_info_ptr->mu_sim_vars_ptr != OPC_NIL)
		{
		/* Update the routed table with the new static flow information. */
		expiration_time = oms_bgutil_static_util_table_entry_update (
			&q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr->table, 
			current_time, qpool_ptr->qmgmt_info_ptr->service_rate,  
			OmsC_Bgutil_Get_Cur);
		
		if (expiration_time != OPC_DBL_INFINITY)
			interval_end_time = expiration_time;
		else
			interval_end_time = 2.0 * current_time;
		
		if (oms_bgutil_flow_mixing_mode_get (qpool_ptr->qmgmt_info_ptr->arch_type) == OmsC_Bgutil_Mixing_Full)
			{
			oms_bgutil_pkt_arrivals_store (q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr, 	
				OPC_NIL, current_time, interval_end_time, OmsC_Bgutil_New_Tracer_All_Flows);

			oms_micro_sim_next_pkt_arrv_time_compute (qpool_ptr->qmgmt_info_ptr,
				q_info_ptr, current_time, OPC_NIL, "Previous", q_id);
			}
		}
	
	if (expiration_time != OPC_DBL_INFINITY) 
		{
		/* Schedule the next interrupt to update the static flow. */
		op_intrpt_schedule_call (expiration_time, q_id, 
			oms_qm_static_bgutil_update, q_info_ptr->parent_queue_pool_ptr);
		}	
	
	FOUT;
	}


void
oms_qm_package_init (void)
	{
	static Boolean  already_initialized = OPC_FALSE;
	
	/** The functions initializes variables used by QoS. **/
	/** It is called from the following files:           **/
	/**                                                  **/
	/** ip_qos_support.ex.c                              **/
	/** ip_qos_attr_def_support.ex.c                     **/
	/** qos_attribute_definer.pr.m                       **/
	/**                                                  **/
	/** The function currently only initializes the      **/
	/** IP_QOS_DEFAULT_PROPERTY global variable storing  **/
	/** the default match property definition type but   **/
	/** more functioniality will be added later.         **/
	FIN (oms_qm_package_init (void));
	
	if (already_initialized == OPC_FALSE)
		{
		IP_QOS_DEFAULT_PROPERTY.property          = OmsC_Qm_Type_of_Service;
		IP_QOS_DEFAULT_PROPERTY.value.tos         = (OmsT_Qm_Tos) OMSC_UNASSIGNED;
		IP_QOS_DEFAULT_PROPERTY.match_operator    = OmsC_Qm_Equals;
		IP_QOS_DEFAULT_PROPERTY.table.num_entries = 0;
		IP_QOS_DEFAULT_PROPERTY.table.value_array = OPC_NIL; 
		already_initialized = OPC_TRUE;
		}
	
	FOUT;
	}
