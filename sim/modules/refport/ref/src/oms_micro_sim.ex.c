/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_micro_sim.ex.c (52850 bytes, 1532 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/**----------- (SECTION-ID) Include Directives -----------**/
#include <oms_micro_sim.h>
#include <oms_tan.h>

/** Header Files dependent oms_micro_sim.h	**/
/** should be included here.				**/

/**----------- (SECTION-DEF) Macros Definitions ----------**/
#define     OMS_MU_SIM_INTERPOLATE(x,xmin,xmax,ymin,ymax) \
	oms_mu_sim_interpolate (x,xmin,xmax,ymin,ymax) 

#define     OMS_MU_SIM_WEIGHTED_SERVICE_TIME(pk_size,rate,q_wt,total_weight) \
	oms_mu_sim_weighted_service_time_get (pk_size, rate, q_wt, total_weight)


/**----------- (SECTION-LFP) Local Function Declarations ------------**/
EXTERN_C_BEGIN
static void
oms_micro_sim_per_q_forwardfill (OmsT_Qm_Queue_Info* updt_q_info_ptr,
	void* clock_time_ptr, Boolean* break_cond_ptr);
EXTERN_C_END
	
static OmsT_Qm_Mu_Sim_Info*
oms_micro_sim_common_vars_mem_alloc (int intf_index);

static OmsT_Qm_Mu_Sim_Vars*
oms_micro_sim_qinfovars_mem_alloc (double current_time, double service_rate);

static void
oms_micro_sim_cgence_file_create (OmsT_Qm_Mu_Sim_Info*	mu_sim_ptr, int intf_index);

static void
oms_micro_sim_dir_name_get (char* dir_name, char* node_name);

static void
oms_micro_sim_find_next_queue (OmsT_Qm_Queue_Pool* qpool_ptr, 
	int *next_q_id_p, OmsT_Qm_Queue_Info** next_q_info_pptr,
	Boolean* update_type_p, int* bg_active_q_cnt_p,
	int* bg_active_donot_service_q_cnt_p, double* next_arrival_p);

static void
oms_micro_sim_wfq_variables_update (OmsT_Qm_Info* qm_intf_mgmt_ptr, 
	OmsT_Qm_Queue_Pool* qpool_ptr, Packet* micro_pkptr, double insertion_time, int enq_id);
	
static double
oms_micro_sim_interarrival_time_compute (OmsT_Qm_Info* q_intf_mgmt_ptr,	
	OmsT_Qm_Queue_Info* q_info_ptr, double current_time, Packet* pkptr,
	const char* bgutil_state);

static double
oms_mu_sim_interpolate (double x, double xmin, double xmax, double ymin, double ymax);

static double
oms_mu_sim_weighted_service_time_get (double pk_size, double service_rate, 
	double q_wt, double total_weight);

static void
oms_micro_sim_statistics_fill_on_convergence (
	OmsT_Qm_Queue_Info* updt_q_info_ptr, double clock_time);

/**----------- (SECTION-EFD) External Function Definitions -----------**/

OMSC_EXPORT extern void
oms_micro_sim_vars_init (OmsT_Qm_Info* q_intf_mgmt_ptr,	
	OmsT_Qm_Queue_Info* q_info_ptr, double current_time)
	{	
	Boolean		mu_sim_enable = OPC_FALSE;
	
	/** Function to intialize micro-sim related variables **/
	/** This function is called when the first tracer pkt **/
	/** arrives in a queue.								  **/
	FIN (oms_micro_sim_vars_init (<args>));
	
	/* Sanity check */
	if (q_intf_mgmt_ptr == OPC_NIL || q_info_ptr == OPC_NIL)
		FOUT;
	
	/* Check if micro-sim can be enabled on this queue */
	mu_sim_enable = OMS_MICRO_SIM_ENABLE_FUNC (q_intf_mgmt_ptr->arch_type) (q_info_ptr);
	
	if (mu_sim_enable)
		{
		/* First tracer packet arrival in this queue	*/
		q_info_ptr->bgutil_active = OPC_TRUE;
		
		/* Allocate and initialize memory to store queue specific micro-sim vars */
		q_info_ptr->mu_sim_vars_ptr = oms_micro_sim_qinfovars_mem_alloc (
			current_time, q_intf_mgmt_ptr->service_rate);
		
		if (!q_intf_mgmt_ptr->iface_bgutil_active)
			{
			/* This is the first time a tracer packet is encountered	*/
			/* on this queue management interface.						*/
			q_intf_mgmt_ptr->iface_bgutil_active = OPC_TRUE;

			/* Allocate memory to store micro-sim variables	*/
			/* common to this interface.					*/
			q_intf_mgmt_ptr->mu_sim_info_ptr = oms_micro_sim_common_vars_mem_alloc (
				q_intf_mgmt_ptr->interface_index);
			}
		}
	else
		{
		/* First tracer packet arrival in this queue	*/
		q_info_ptr->bgutil_active = OPC_FALSE;
		}
		
	FOUT;	
	}
	
static OmsT_Qm_Mu_Sim_Info*
oms_micro_sim_common_vars_mem_alloc (int intf_index)
	{
	OmsT_Qm_Mu_Sim_Info* 	mu_sim_ptr = OPC_NIL;
	static Pmohandle		mu_sim_pmhandle = OPC_PMO_INVALID;
	
	FIN (oms_micro_sim_common_vars_mem_alloc ());
	
	/* Define pool memory */
	if (mu_sim_pmhandle == OPC_PMO_INVALID)
		{
		mu_sim_pmhandle = op_prg_pmo_define ("QM Micro-Sim Common Vars",
			sizeof (OmsT_Qm_Mu_Sim_Info), 10);
		
		if (mu_sim_pmhandle == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define Pool memory for Micro-Sim Common Vars", OPC_NIL);
		}
	
	/* Allocate memory from the pool */
	mu_sim_ptr = (OmsT_Qm_Mu_Sim_Info*) op_prg_pmo_alloc (mu_sim_pmhandle);
	
	if (mu_sim_ptr == OPC_NIL)
		oms_qm_error ("Unable to allocate memory for Micro-Sim Common Vars", OPC_NIL);
	
	/* Initialize the data structure members */
	mu_sim_ptr->called_by_sue 	= OPC_FALSE;
	mu_sim_ptr->q_clock_time 	= 0.0;
	mu_sim_ptr->q_tick			= 0.0;
	mu_sim_ptr->stats_pmh		= OPC_PMO_INVALID;
	mu_sim_ptr->wfq_fptr		= OPC_NIL;
	mu_sim_ptr->cvg_fptr		= OPC_NIL;
	mu_sim_ptr->num_mu_sim_packets	= 0;
	mu_sim_ptr->q_state_freeze		= OPC_FALSE;
	mu_sim_ptr->finish_flags = INIT_ALL_FLAGS (mu_sim_ptr->finish_flags);
	mu_sim_ptr->cnvg_flags   = INIT_ALL_FLAGS (mu_sim_ptr->cnvg_flags);
	mu_sim_ptr->next_stat_update_time	= -1.0;
	mu_sim_ptr->prev_stat_update_time	= 0.0;
	mu_sim_ptr->random_t				= -1.0;
	mu_sim_ptr->cvg_sampling_intvl	  	= -1.0;

	/* Define a pool memory to store statistic (value,time) pairs */
	mu_sim_ptr->stats_pmh = op_prg_pmo_define (
		"QM Statistic Value Storage", sizeof (OmsT_Qm_Stat_Value), 1000);
	
	if (mu_sim_ptr->stats_pmh == OPC_PMO_INVALID)
		oms_qm_error ("Unable to define pool for Statistic Value Storage", OPC_NIL);
	
	oms_micro_sim_cgence_file_create (mu_sim_ptr, intf_index);
	
	FRET (mu_sim_ptr);
	}
	
static void
oms_micro_sim_cgence_file_create (OmsT_Qm_Mu_Sim_Info*	mu_sim_ptr, int intf_index)
	{
	char    	file_name [256] = "\0";
    char    	fname_ext [256] = "\0";	
    char    	final_fname [1024] = "\0";
	char		dir_name [256] = "\0";
	char		node_name [256] = "\0";	
	static int	cgence_file_create = -1;
	
	/* Function to open convergence data file which will contain info	*/
	/* regarding convergence related steps taken.						*/
	FIN (oms_micro_sim_cgence_file_create (OmsT_Qm_Mu_Sim_Info*	mu_sim_ptr));

	/* If not checked yet in this simulation, check if user */
	/* needs this convergence information printed out.		*/
	if (cgence_file_create == -1)
		{
		cgence_file_create = 0;
		
		if (op_ima_sim_attr_exists ("convergence_data_file_write") == OPC_TRUE)
			cgence_file_create = 1;
		}
	
	if (cgence_file_create == 1)
		{
		oms_micro_sim_dir_name_get (dir_name, node_name);
		
        /* Extend the file name with node name and interface index */
        sprintf (fname_ext, "%s-convergence_data_IF%d.gdf", node_name, intf_index); 			
        strcat (file_name, fname_ext);

        strcpy (final_fname, dir_name);
        strcat (final_fname, file_name);

		mu_sim_ptr->cvg_fptr = fopen (final_fname, "w");
        }

	FOUT;
	}
	
static void
oms_micro_sim_dir_name_get (char* dir_name, char* node_name)
	{
	static Boolean	dir_name_get_flag = OPC_FALSE;
    static char		node_name_l [OMSC_HNAME_MAX_LEN] = "\0";
	static char		dir_name_l [256] = "\0";
	
    Boolean dir_name_obtained = OPC_FALSE;
	
	FIN (oms_micro_sim_dir_name_get (void));

	oms_tan_hname_get (op_topo_parent (op_id_self ()), node_name_l);
	oms_tan_dotted_hname_to_underscores (node_name_l);
	
	/* Perform this only once in a simulation */
	if (dir_name_get_flag == OPC_FALSE)
		{
		/* Obtain the primary model directory so that a file could  */
		/* be opened there.                                         */
		dir_name_obtained = oms_tan_primary_model_dir_name_get (dir_name_l);

		if (dir_name_obtained == OPC_TRUE)
			strcat (dir_name_l, "/");
		else
			strcat (dir_name_l, "./");
		
		dir_name_get_flag = OPC_TRUE;
		}
	
	strcpy (dir_name, dir_name_l);
	strcpy (node_name, node_name_l);
	
	FOUT;	
	}


static OmsT_Qm_Mu_Sim_Vars*
oms_micro_sim_qinfovars_mem_alloc (double current_time, double service_rate)
	{
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	static Pmohandle		mu_sim_vars_pmhandle = OPC_PMO_INVALID;
	/** Function to allocate and initialize structure to	**/
	/** store queue specific micro-sim variables.			**/
	FIN (oms_micro_sim_qinfovars_mem_alloc (void));
	
	/* Define pool memory */
	if (mu_sim_vars_pmhandle == OPC_PMO_INVALID)
		{
		mu_sim_vars_pmhandle = op_prg_pmo_define ("QM Micro-Sim Queue Info Vars",
			sizeof (OmsT_Qm_Mu_Sim_Vars), 30);
	
		if (mu_sim_vars_pmhandle == OPC_PMO_INVALID)
			oms_qm_error ("Unable to define pool for Micro-Sim Queue Info Vars", OPC_NIL);
		}
	
	/* Allocate memory from the pool */
	mu_sim_vars_ptr = (OmsT_Qm_Mu_Sim_Vars*) op_prg_pmo_alloc (mu_sim_vars_pmhandle);
	
	if (mu_sim_vars_ptr == OPC_NIL)
		oms_qm_error ("Unable to allocate memory for Micro-Sim QInfo Vars", OPC_NIL);
	
	/* Initialize the variables */
	mu_sim_vars_ptr->next_pkt_arrival_time = current_time;
	/* Create a routed table state - assume service of links only */
	mu_sim_vars_ptr->bgutil_routed_state_ptr = oms_bgutil_routed_state_create (
		UNITS_IN_BPS, DO_NOT_SCALE);
	mu_sim_vars_ptr->last_action_time = 0.0;
	mu_sim_vars_ptr->arrival_time_array = OPC_NIL;
	mu_sim_vars_ptr->vat_array = OPC_NIL;
	
	/* Save the pk_work_proc_state_ptr in the bgutil_routed_state_ptr.*/
	mu_sim_vars_ptr->bgutil_routed_state_ptr->pk_work_proc_state_ptr =
		oms_bgutil_router_work_proc_state_create (service_rate);

	/* Allocate memory and perform initialization for qsize stat collectors */
	mu_sim_vars_ptr->qsize_stat_data_ptr = (OmsT_Stat_Data *) oms_stat_info_create ();
	
	FRET (mu_sim_vars_ptr);
	}
OMSC_EXPORT extern void
oms_micro_sim_next_pkt_arrv_time_compute (OmsT_Qm_Info* q_intf_mgmt_ptr,	
	OmsT_Qm_Queue_Info* q_info_ptr, double insert_time, Packet* pkptr,
	const char* bgutil_state, int queue_id)
	{
	double ia_time;
	double 	micro_sim_end_time;
	char 	tstr [64];
	
	/** This function computes the arrival time of next bgutil packet.	**/
	/** It should be computed based on interarrival PDF specified.		**/
	FIN (oms_micro_sim_next_pkt_arrv_time_compute (<args>));

	if (oms_bgutil_flow_mixing_mode_get (q_intf_mgmt_ptr->arch_type) == OmsC_Bgutil_Mixing_Full)
	   	{
		/* At the beginning of a micro_sim for a new tracer packet,	*/
		/* insertion time and end times are the same. So create a 	*/
		/* fictious interval to generate arrivals.					*/
		micro_sim_end_time = q_intf_mgmt_ptr->mu_sim_info_ptr->q_clock_time;
	
		if (insert_time == micro_sim_end_time)
			micro_sim_end_time = 2.0 * insert_time;

		
		q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time = 
			oms_bgutil_next_pkt_arrv_time_compute (
				q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr, 
				insert_time, micro_sim_end_time);
	
		}
	else
		{
		ia_time = oms_micro_sim_interarrival_time_compute (q_intf_mgmt_ptr, 
			q_info_ptr, insert_time, pkptr, bgutil_state);	
	
	
		if (ia_time == OPC_DBL_INFINITY)
			{
			q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time = OPC_DBL_INFINITY;
			}
		else
			{		
			if (q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time == OPC_DBL_INFINITY)
				{
				/* Reset the value if arrival time had been set to Infinity earlier */
				q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time = insert_time + ia_time;
				}
			else
				{
				/* Update next packet arrival time */
				q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time += ia_time;
				}
			}

		}

	sprintf (tstr, "micro_sim_%d", q_intf_mgmt_ptr->interface_index);
	
	if (LTRACE_MICRO_SIM || op_prg_odb_ltrace_active (tstr))
		{
		char	arrvl_time [64];
		char	str1 [128];			
		
		if (q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time == OPC_DBL_INFINITY)
			strcpy (arrvl_time, "<infinity>");
		else
			sprintf (arrvl_time, "%f", q_info_ptr->mu_sim_vars_ptr->next_pkt_arrival_time);
		
		sprintf (str1, "Next packet will arrive in queue id [%d] at [%s secs] ", 
			queue_id, arrvl_time);
			
		op_prg_odb_print_major (str1, OPC_NIL);
		}	

	FOUT;
	}

OMSC_EXPORT extern Packet*
oms_micro_sim_packet_generate (OmsT_Qm_Queue_Info* q_info_ptr, double insert_time, 
	double micro_sim_end_time)
	{
	int			bits_per_packet_int;
	double      bits_per_packet; 
	Packet* 	pkptr = OPC_NIL;
	Ici*		oms_qm_ici_ptr = OPC_NIL;
	
	OmsT_Qm_Arch_Type                       arch_type;
	OmsT_Qm_Mu_Sim_Vars*                	mu_sim_vars_ptr = OPC_NIL;
	OmsT_Bgutil_Base_Work_Proc_State*       base_proc_state_ptr = OPC_NIL;
	OmsT_Bgutil_Router_Work_Proc_State*     pk_work_proc_state_ptr = OPC_NIL;
	
	/** Function to generate a micro sim packet **/
	FIN (oms_micro_sim_packet_generate (<args>));

	/* Obtain the architecture type (IP, ATM, ...). */
	arch_type = q_info_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->arch_type;
	
	if (oms_bgutil_flow_mixing_mode_get (arch_type) == OmsC_Bgutil_Mixing_Full)
		{
		bits_per_packet_int = oms_bgutil_pkt_size_compute (
			q_info_ptr->mu_sim_vars_ptr->bgutil_routed_state_ptr, 
			insert_time, micro_sim_end_time);
		}
	else
		{
		mu_sim_vars_ptr = q_info_ptr->mu_sim_vars_ptr;

		/* If ATM queue set the packet size to the ATM cell size. */
		if (arch_type == OmsC_Qm_ATM)
			{
			bits_per_packet_int = 424;
		    }
		else
			{		
			/* Call oms_bgutil to find the packet length */
			oms_bgutil_routed_utilization_get_core (mu_sim_vars_ptr->bgutil_routed_state_ptr,
				(Packet *) OPC_NIL, mu_sim_vars_ptr->next_pkt_arrival_time, 
				0.0 /*don't care service rate */,
				OPC_NIL, OPC_NIL,
				&bits_per_packet, OPC_NIL, OmsC_Bgutil_Get_Cur);
	
	
			/* Cache the work state ptr */
			pk_work_proc_state_ptr = (OmsT_Bgutil_Router_Work_Proc_State*) 
				mu_sim_vars_ptr->bgutil_routed_state_ptr->pk_work_proc_state_ptr;
	
			/* Cast to a base procedure state ptr. */ 
			base_proc_state_ptr = (OmsT_Bgutil_Base_Work_Proc_State *) &pk_work_proc_state_ptr->base_state;

			/* Load distribution if the average packet size has changed */
			/* since the last time it was computed. Else reuse already	*/
			/* loaded distribution.										*/
			if (bits_per_packet != base_proc_state_ptr->last_seen_pk_size)
				oms_bgutil_pk_size_dist_update (base_proc_state_ptr, bits_per_packet);
	
			/* Obtain outcome of the distribution */
			bits_per_packet_int = 
				oms_bgutil_pk_size_compute (base_proc_state_ptr->last_seen_pk_size_dist_ptr);
			}	
		}
	
	/* Create a new packet with the computed size */
	pkptr = op_pk_create (bits_per_packet_int);

	/* This ICI is resident only for the life of this packet 	*/
	/* SO it is OK to create this ICI even if it mu-sim in ATM.	*/	
	/* Setup an ICI with arrival time.	*/
	oms_qm_ici_ptr = op_ici_create ("ip_qos_info");
    op_ici_attr_set (oms_qm_ici_ptr, "arrival_time", insert_time);
    op_pk_ici_set (pkptr, oms_qm_ici_ptr);

	/* Mark this packet with a special flag */
	op_pk_encap_flag_set (pkptr, OMSC_MICRO_SIM_PACKET_MARKER);

	FRET (pkptr);
	}


OMSC_EXPORT extern void
oms_micro_sim_queue_backfill (OmsT_Qm_Info* qm_intf_mgmt_ptr, 
	OmsT_Qm_Queue_Info* q_info_ptr, double clock_time, OmsT_Qm_Pkt_Info pk_info,
	int enqueue_q_id)
	{	
	Boolean 	insert_ok = OPC_FALSE;
	double		insertion_time = 0.0;	
	Packet*		micro_pkptr = OPC_NIL;
	char		str1 [128], str2 [128];
	Ici*		qm_ici_ptr = OPC_NIL;
	Compcode    convergence_status = OPC_COMPCODE_FAILURE;
	char		tstr [64];
	Boolean		mu_sim_trace_active = OPC_FALSE;
	
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	
	/** Function backfill a queue between two explicit packets **/	
	FIN (oms_micro_sim_queue_backfill (<args>));
	
	/* Cache the per-q specific micro-sim variables */
	mu_sim_vars_ptr = q_info_ptr->mu_sim_vars_ptr;
	mu_sim_info_ptr = qm_intf_mgmt_ptr->mu_sim_info_ptr;
	sprintf (tstr, "micro_sim_%d", qm_intf_mgmt_ptr->interface_index);
	mu_sim_trace_active = LTRACE_MICRO_SIM || op_prg_odb_ltrace_active (tstr);
	
	while (mu_sim_vars_ptr->next_pkt_arrival_time <= clock_time)
		{
		/* Find the arrival time of next micro-packet */
		insertion_time = mu_sim_vars_ptr->next_pkt_arrival_time;
		
		/* Generate a micro-packet based on packet size distribution */
		micro_pkptr = oms_micro_sim_packet_generate (q_info_ptr, insertion_time,
			mu_sim_info_ptr->q_clock_time);		

		/* Insert the packet into its queue */
		insert_ok = Oms_Qm_Packet_Enqueue (micro_pkptr, qm_intf_mgmt_ptr, 
			q_info_ptr, pk_info, insertion_time, enqueue_q_id);	
		
		if (insert_ok == OPC_FALSE)
			{
			/* Keep track of the sum of the weights of all active queues.	*/				
			oms_micro_sim_wfq_variables_update (qm_intf_mgmt_ptr, 
				q_info_ptr->parent_queue_pool_ptr,
				micro_pkptr, insertion_time, enqueue_q_id);

			oms_qm_statistics_store (qm_intf_mgmt_ptr, 
				q_info_ptr, insertion_time,	OPC_DBL_INFINITY /* packets dropped */, 
				(double) op_pk_total_size_get (micro_pkptr));

			if (mu_sim_trace_active)
				{
				/* In case of buffer overflow */
				op_prg_odb_print_major ("Packet dropped due to overflow", OPC_NIL);
				}
			
			mu_sim_info_ptr->cnvg_flags = SET_Q_SIZE_CNVG_PK_DROP (mu_sim_info_ptr->cnvg_flags);
			
			qm_ici_ptr = op_pk_ici_get (micro_pkptr);
			op_ici_destroy (qm_ici_ptr);
			op_pk_destroy (micro_pkptr);
			
			if (mu_sim_info_ptr->wfq_fptr != OPC_NIL)
				{
				fprintf (mu_sim_info_ptr->wfq_fptr, 
					"\nMicro-sim Packet Dropped from queue id [%d] due to overflow whose q_size is [%f]\n",
					enqueue_q_id, oms_buffer_num_packets_get (q_info_ptr->buffer_handle));	
    
				fprintf (mu_sim_info_ptr->wfq_fptr, "Current Time is %f\n", insertion_time);
				}

			if (mu_sim_info_ptr->called_by_sue)
				{
				/* Update statistics to monitor mean/std-deviation */				
				convergence_status = oms_qm_convergence_check (qm_intf_mgmt_ptr, 
					q_info_ptr, insertion_time, 
					oms_buffer_num_packets_get (q_info_ptr->buffer_handle));
				}
			}
		else
			{			
			/* A micro-sim packet has been successfully enqueued */
			
			/** TODO: Update Packet Queued Statistic **/
			if (mu_sim_trace_active)
				{
				sprintf (str1, "Packet enqueued in queue id [%d] at [%f secs]", 
					enqueue_q_id, insertion_time);
				sprintf (str2, "Size of queue id [%d] is [%f]", 
					enqueue_q_id,
					oms_buffer_num_elements_get (q_info_ptr->buffer_handle));
				op_prg_odb_print_major ("Micro Sim packet is being enqueued in backfill", 
					str1, str2, OPC_NIL);
				}		

			/* Keep track of the sum of the weights of all active queues.	*/				
			oms_micro_sim_wfq_variables_update (qm_intf_mgmt_ptr, 
				q_info_ptr->parent_queue_pool_ptr,
				micro_pkptr, insertion_time, enqueue_q_id);
				
			/* Queue backfill can be called to perform 	*/
			/*		1) Micro-sim System Update (SUE)	*/
			/*		2) Update during service in Dqueue  */
			/*		3) Update if a queue is non-empty	*/
			oms_qm_statistics_store (qm_intf_mgmt_ptr, q_info_ptr, insertion_time, 
				OPC_DBL_UNDEF /* don't store q_delay stats */, 
				(double) op_pk_total_size_get (micro_pkptr));
				
			/* Update the counter tracking the number of */
			/* micro-sim packets in the interface buffer */
			mu_sim_info_ptr->num_mu_sim_packets ++;
			
			if (mu_sim_info_ptr->called_by_sue)
				{
				/* Update statistics to monitor mean/std-deviation */				
				convergence_status = oms_qm_convergence_check (
					qm_intf_mgmt_ptr, q_info_ptr, insertion_time, 
					oms_buffer_num_packets_get (q_info_ptr->buffer_handle) - 1.0);

				if ((!qm_intf_mgmt_ptr->processor_busy) &&
					(oms_buffer_pool_num_packets_get (qm_intf_mgmt_ptr->buffer_pool_handle) == 1.0))
					{
					/* Being the only packet in the system, the micro-sim	*/
					/* clock can be advanced to this time as there are no	*/
					/* pending packets to be serviced.						*/
					mu_sim_info_ptr->q_tick = insertion_time;
					}				
				}
			}

		if (((convergence_status == OPC_COMPCODE_SUCCESS) || CONVERGENCE_IN_DEQUEUE (mu_sim_info_ptr->cnvg_flags) || 
			FORCED_CONVERGENCE (mu_sim_info_ptr->cnvg_flags)) && (mu_sim_info_ptr->called_by_sue))
			{
			if (FORCED_CONVERGENCE (mu_sim_info_ptr->cnvg_flags))
				sprintf (str1, "FORCING convergence at [%f] seconds in enqueue\n", insertion_time);
			else
				sprintf (str1, "Convergence reached at [%f] seconds in enqueue\n", insertion_time);

			if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
				fprintf (mu_sim_info_ptr->cvg_fptr, str1);
				
			if (mu_sim_trace_active)
				op_prg_odb_print_major (str1, OPC_NIL);
			
			/* Stop backfill and go forward in time. Update queues  */
			/* with packets. Number of packets is determined on the */
			/* convergence of mean/std-dev of queue depths.			*/ 			
			oms_micro_sim_queue_forwardfill (qm_intf_mgmt_ptr, insertion_time);			
			
			mu_sim_info_ptr->cnvg_flags = SET_Q_SIZE_CONVERGENCE (mu_sim_info_ptr->cnvg_flags);
			
			break;  
			}
		else
			{ 
			/* Compute arrival time for next packet in this queue */
			oms_micro_sim_next_pkt_arrv_time_compute (qm_intf_mgmt_ptr, 
				q_info_ptr, insertion_time, OPC_NIL, "Previous", enqueue_q_id);			
			}
		}

	FOUT;
	}


static void
oms_micro_sim_wfq_variables_update (OmsT_Qm_Info* qm_intf_mgmt_ptr, 
	OmsT_Qm_Queue_Pool* qpool_ptr, Packet* micro_pkptr, 
	double insertion_time, int enq_id)
	{
	
	double		delta_time = 0.0;
	Ici*		qm_ici_ptr = OPC_NIL;
	double		enq_weight = 0.0;
	double		prev_event_time = 0.0;
	FILE*		wfq_fp = OPC_NIL;
	
	/** This function updates WFQ variables during micro-simulation	**/
	FIN (oms_micro_sim_wfq_variables_update (OmsT_Qm_Info*, Packet*, double));

	/* Cache the weight of the queue in which micro-packet is enqueued */
	(OMS_ATTRIBUTE_GET_FUNC (qm_intf_mgmt_ptr->arch_type)) 
		(qpool_ptr, OmsC_Qm_Weight, enq_id, &enq_weight);

	wfq_fp 		= qm_intf_mgmt_ptr->mu_sim_info_ptr->wfq_fptr;		
	qm_ici_ptr	= op_pk_ici_get (micro_pkptr);

	if ((oms_buffer_pool_num_packets_get (qm_intf_mgmt_ptr->buffer_pool_handle) == 1) &&
		((qm_intf_mgmt_ptr->prev_pkt_departure_time < insertion_time) ||
		 (!qm_intf_mgmt_ptr->processor_busy)))
		{
		/** If all packets in the system have been serviced or if 		**/
		/** there were no packets in the system till now, initialize	**/
		/** queue scheme specific variables.							**/

		/* Initialize pool-wide, pool-local and queue-local	*/
		/* variables starting from the root-pool.			*/				
		oms_qm_initialize_all_pools (qm_intf_mgmt_ptr->child_queue_pool_ptr, insertion_time);

		/* Mu-Sim override */
		qpool_ptr->last_real_time		= insertion_time;
		qpool_ptr->total_active_weight 	= enq_weight;								
		op_ici_attr_set (qm_ici_ptr, "virtual_arrival_time", 0.0);
		
		if (wfq_fp != OPC_NIL)
			{
			fprintf (wfq_fp, 
				"\nMicro-sim Packet Arrival in queue id [%d] and q_size is [%f]\n",
				enq_id, oms_buffer_num_packets_get (qpool_ptr->queue_info_parray[enq_id]->buffer_handle));
	
			fprintf (wfq_fp, "Total Active Weight is [%d]\n", qpool_ptr->total_active_weight);
    
			fprintf (wfq_fp, "%s\n",
				"Current Time        Virtual Time        Q2 Fin Time         Q1 Fin Time");

			fprintf (wfq_fp, "%-20f%-20f%-20f%-20f\n", insertion_time, qpool_ptr->last_virtual_time,
				((OmsT_Qm_WFQ_Vars*) qpool_ptr->queue_info_parray[0]->
					qscheme_vars_ptr)->previous_finish_time,
				((OmsT_Qm_WFQ_Vars*) qpool_ptr->queue_info_parray[1]->
					qscheme_vars_ptr)->previous_finish_time);		
			}
		
		/* Reaching this stage means, a packet in			*/
		/* micro-sim has arrived and can be sent immdtly.	*/
		qpool_ptr->queue_to_service 			= enq_id;
		qm_intf_mgmt_ptr->qpool_in_service_ptr	= qpool_ptr;
		}
	else
		{
		/* During micro-sim, "last_real_time" variable might not be updated 	*/
		/* at the end of packet service completion. So there are three cases	*/
		/* that need to be handled.												*/
		/*																		*/
		/*		1. This packet arrived while a packet is in service. So 		*/
		/*			"last_real_time" variable should be updated.				*/
		/*		2. This packet arrived after a packet which arrived while no 	*/
		/*			packets are in service. So "last_real_time" is updated.		*/
		/*		3. This packet arrives after a packet which arrived while a 	*/
		/*			packet was in service. But packet service is done when 		*/
		/*			this packet arrives. "last_real_time" is stale.				*/

		/* Default the last action time to `last_real_time` */
		prev_event_time = qpool_ptr->last_real_time;
		
		/* Change last action time only if case (3) above holds true */
		if ((qm_intf_mgmt_ptr->prev_pkt_departure_time > prev_event_time) &&
			(qm_intf_mgmt_ptr->prev_pkt_departure_time <= insertion_time))
			prev_event_time = qm_intf_mgmt_ptr->prev_pkt_departure_time;
		
		/* Compute time elapsed since last event time */
		delta_time = insertion_time - prev_event_time;	
		
		/* Update the active weight of the system */
		if (qpool_ptr->total_active_weight != 0)
			{
			qpool_ptr->last_virtual_time = qpool_ptr->last_virtual_time + 
				(delta_time) / qpool_ptr->total_active_weight * qpool_ptr->total_weight;
			}	
		
		/* The virtual arrival time is inserted in the ICI. It is the   */
		/* virtual arrival time of the packet which will be used in the */
		/* WFQ equation later.											*/	
		op_ici_attr_set (qm_ici_ptr, "virtual_arrival_time", qpool_ptr->last_virtual_time);		
	
		if (wfq_fp != OPC_NIL)
			{
			fprintf (wfq_fp, "\nMicro-sim Packet Arrival in queue id [%d] and q_size is [%f]\n",
				enq_id, oms_buffer_num_packets_get (qpool_ptr->queue_info_parray[enq_id]->buffer_handle));
	
			fprintf (wfq_fp, "Total Active Weight is [%d]\n", qpool_ptr->total_active_weight);
    
			fprintf (wfq_fp, "%s\n",
				"Current Time        Virtual Time        Q0 Fin Time         Q1 Fin Time");

			fprintf (wfq_fp, "%-20f%-20f%-20f%-20f\n", insertion_time, qpool_ptr->last_virtual_time,
				((OmsT_Qm_WFQ_Vars*) qpool_ptr->queue_info_parray[0]->
					qscheme_vars_ptr)->previous_finish_time,
				((OmsT_Qm_WFQ_Vars*) qpool_ptr->queue_info_parray[1]->
					qscheme_vars_ptr)->previous_finish_time);		
			}
		
		/* Keep track of the sum of the weights of all active queues.	*/
		/* It will be used in the WFQ equation later.					*/	
		if (oms_buffer_pool_num_packets_get (qm_intf_mgmt_ptr->buffer_pool_handle) == 1)
			{
			if ((qpool_ptr->queue_to_service != OMSC_NO_QUEUES_IN_SERVICE) &&
				(enq_id != qpool_ptr->queue_to_service))
				{
				/* If the new packet is inserted while 	*/
				/* the last packet in the pool is being	*/
				/* serviced from another queue.			*/
				qpool_ptr->total_active_weight += enq_weight;			
				}
			else if (qpool_ptr->queue_to_service == OMSC_NO_QUEUES_IN_SERVICE)
				{
				/* If the newly inserted packet is the only	*/
				/* packet in the whole pool, total_wt = q_wt*/
				qpool_ptr->total_active_weight = enq_weight;
				}
			}
		else if (oms_buffer_num_packets_get (
			qpool_ptr->queue_info_parray[enq_id]->buffer_handle) == 1)
			{
			if (enq_id != qpool_ptr->queue_to_service)
				{
				/* If there are packets in the system 	*/
				/* already, total_wt += enq_wt			*/			
				qpool_ptr->total_active_weight += enq_weight;
				}
			}
		
		/* Update the event occurence time */
		qpool_ptr->last_real_time = insertion_time;	
		}

	
	FOUT;
	}
			
OMSC_EXPORT extern int
oms_micro_sim_system_update (OmsT_Qm_Info* qm_intf_mgmt_ptr, 
	OmsT_Qm_Queue_Pool** enq_qpool_pptr, Boolean update_type)
	{
	int		update_q_id;
	char	str1 [128];
	double	next_arrival = 0.0;
	int		next_q_id = OPC_INT_UNDEF;
	int		bgutil_active_do_not_service_q_count;
	int		bgutil_active_q_count;
	char	tstr [64];

	OmsT_Qm_Queue_Info 		*next_q_info_ptr = OPC_NIL;	
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;

	/** Micro simulation System Update Engine to update all queues **/
	FIN (oms_micro_sim_system_update (qm_intf_mgmt_ptr, q_info_ptr));
	
	/* Update all queues which have work remaining from previous visit  */
	/* of the system of queues except this queue being treated.			*/
	
	bgutil_active_q_count = 0;
	bgutil_active_do_not_service_q_count = 0;
	update_q_id = 0;			
	mu_sim_info_ptr = qm_intf_mgmt_ptr->mu_sim_info_ptr;
	next_arrival = mu_sim_info_ptr->q_clock_time;
	sprintf (tstr, "micro_sim_%d", qm_intf_mgmt_ptr->interface_index);
	
	if (LTRACE_MICRO_SIM || op_prg_odb_ltrace_active (tstr))
		{
		sprintf (str1, "Queue tick time is [%f]", mu_sim_info_ptr->q_tick);
		op_prg_odb_print_major (str1, OPC_NIL);
		}
	
	if ((oms_buffer_pool_num_packets_get (qm_intf_mgmt_ptr->buffer_pool_handle) > 0) &&
		(update_type == NO_UPDATE_ON_RESIDUAL_WORK) && !DEPARTURES_DONE (mu_sim_info_ptr->finish_flags))
		{
		/* Wait for all work to be done before  */
		/* new work is created in the system.	*/
		
		/* However, do not wait on residual work*/
		/* if it has been determined that there */
		/* will be no departures.				*/
		FRET (OPC_INT_UNDEF);
		}
	
	/* Find the queue with next packet arrival */
	oms_micro_sim_find_next_queue (qm_intf_mgmt_ptr->child_queue_pool_ptr, 
		&next_q_id, &next_q_info_ptr, &update_type, &bgutil_active_q_count,
		&bgutil_active_do_not_service_q_count, &next_arrival);
	
	if (bgutil_active_do_not_service_q_count == bgutil_active_q_count)
		{
		/* If there are no more arrivals in the	*/
		/* specified interval, set a flag to 	*/
		/* signal the invoker of this procedure	*/
		mu_sim_info_ptr->finish_flags = SET_ARRIVALS_DONE (mu_sim_info_ptr->finish_flags);
		
		FRET (next_q_id);
		}

	if (update_type != BACKFILL_DURING_SERVICE)
		{
		/* Update the queue in which the next packet arrives */
		oms_micro_sim_queue_backfill (qm_intf_mgmt_ptr, 
			next_q_info_ptr, next_arrival, next_q_info_ptr->pkt_info,
			next_q_id);
		}

	/* Pass the qpool with next micro-packet arrival to invoker */
	*enq_qpool_pptr = next_q_info_ptr->parent_queue_pool_ptr;
	
	FRET (next_q_id);
	}


static void
oms_micro_sim_find_next_queue (OmsT_Qm_Queue_Pool* qpool_ptr, 
	int *next_q_id_p, OmsT_Qm_Queue_Info** next_q_info_pptr,
	Boolean* update_type_p, int* bg_active_q_cnt_p,
	int* bg_active_donot_service_q_cnt_p, double* next_arrival_p)
	{
	int		ith_queue, ith_pool;
	double	backfill_on_service_boundary;
	
	OmsT_Qm_Queue_Info* 	updt_q_info_ptr = OPC_NIL;	
	OmsT_Qm_Queue_Pool*		ith_pool_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	
	FIN (oms_micro_sim_find_next_queue (qpool_ptr, proc));
	
	if (qpool_ptr->queue_info_parray != OPC_NIL)
		{
		for (ith_queue = 0; ith_queue < qpool_ptr->attributes_ptr->no_queues; ith_queue ++)
			{
			updt_q_info_ptr = qpool_ptr->queue_info_parray [ith_queue];
			
			if (!updt_q_info_ptr->bgutil_active)
				continue;
			
			(*bg_active_q_cnt_p)++;
			
			mu_sim_info_ptr = qpool_ptr->qmgmt_info_ptr->mu_sim_info_ptr;
			mu_sim_vars_ptr = updt_q_info_ptr->mu_sim_vars_ptr;
			
			backfill_on_service_boundary = mu_sim_info_ptr->q_tick;

			if (backfill_on_service_boundary > mu_sim_info_ptr->q_clock_time)
				backfill_on_service_boundary = mu_sim_info_ptr->q_clock_time;

			if (mu_sim_vars_ptr->next_pkt_arrival_time <= backfill_on_service_boundary)
				{
				/* Backfill this queue if it had arrivals while */
				/* previous packet was being processed.			*/
				oms_micro_sim_queue_backfill (qpool_ptr->qmgmt_info_ptr, 
					updt_q_info_ptr, backfill_on_service_boundary, 
					updt_q_info_ptr->pkt_info, ith_queue);	
			
				*update_type_p = BACKFILL_DURING_SERVICE;
				*next_q_id_p   = ith_queue;
				}
		
			if (mu_sim_vars_ptr->next_pkt_arrival_time <= *next_arrival_p) 
				{
				/* Obtain the queue info which has next arrival */
				*next_arrival_p   = mu_sim_vars_ptr->next_pkt_arrival_time;
				*next_q_info_pptr = updt_q_info_ptr;
				*next_q_id_p 	  = ith_queue;
				}

				
		if (mu_sim_vars_ptr->next_pkt_arrival_time > mu_sim_info_ptr->q_clock_time)
			(*bg_active_donot_service_q_cnt_p) ++;
			}
		}
	else if (qpool_ptr->queue_pool_parray != OPC_NIL)
		{
		for (ith_pool = 0; ith_pool < qpool_ptr->attributes_ptr->no_queues; ith_pool ++)
			{
			ith_pool_ptr = qpool_ptr->queue_pool_parray [ith_pool];
			
			oms_micro_sim_find_next_queue (ith_pool_ptr, 
				next_q_id_p, next_q_info_pptr,update_type_p, bg_active_q_cnt_p,
				bg_active_donot_service_q_cnt_p, next_arrival_p);

			}
		}
	
	FOUT;
	}


/**----------- (SECTION-LFD) Local Function Definitions -----------**/

static double
oms_micro_sim_interarrival_time_compute (OmsT_Qm_Info* q_intf_mgmt_ptr,	
	OmsT_Qm_Queue_Info* q_info_ptr, double insert_time, Packet* pkptr,
	const char* bgutil_state)
	{
	
	double	routed_packets_per_sec;
	double	interarrival_time;
	OmsT_Bgutil_Router_Work_Proc_State* 	pk_work_proc_state_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Vars*					mu_sim_vars_ptr = OPC_NIL;
	
	/** Function to compute inter-arrival time between packets	**/
	/** This function is used only during forwardfill. The ia	**/
	/** time computed by this procedure is an approximate rela	**/
	/** -tive to the ia time computed by next_pkt_arrv_time_	**/
	/** -compute procedure as this function does pick a value	**/
	/** out of the sorted arrival_time list.					**/
	FIN (oms_micro_sim_interarrival_time_compute (<args>));
	
	mu_sim_vars_ptr = q_info_ptr->mu_sim_vars_ptr;
	
	if (!strcmp (bgutil_state, "Previous"))
		{
		oms_bgutil_routed_utilization_get_core (mu_sim_vars_ptr->bgutil_routed_state_ptr,
			pkptr, insert_time, q_intf_mgmt_ptr->service_rate,
			&routed_packets_per_sec, OPC_NIL,
			OPC_NIL, OPC_NIL, OmsC_Bgutil_Get_Prev);
		}
	else
		{
		oms_bgutil_routed_utilization_get_core (mu_sim_vars_ptr->bgutil_routed_state_ptr,
			pkptr, insert_time, q_intf_mgmt_ptr->service_rate,
			&routed_packets_per_sec, OPC_NIL,
			OPC_NIL, OPC_NIL, OmsC_Bgutil_Get_Cur);
		}
	
	pk_work_proc_state_ptr = (OmsT_Bgutil_Router_Work_Proc_State*) 
		mu_sim_vars_ptr->bgutil_routed_state_ptr->pk_work_proc_state_ptr;
	
	if (routed_packets_per_sec == 0.0)
		{
		interarrival_time = OPC_DBL_INFINITY;
		}
	else
		{
		/* Compute intearrival time based on the configured distribution */
		interarrival_time = oms_bgutil_job_interarrival_compute (
			&pk_work_proc_state_ptr->base_state, 
			routed_packets_per_sec, 
			0.0 /*don't care */);
		}

	FRET (interarrival_time);
	}


OMSC_EXPORT void
oms_micro_sim_queue_forwardfill (OmsT_Qm_Info* qm_intf_mgmt_ptr, double cur_time)
	{	
	double					clock_time = 0.0;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	
	/** Function to perform forward fill of packets once the **/
	/** queue sizes of all queues have converged. Steps are  **/
	/**	  1. Deplete existing packets in the queue.		 	 **/
	/**	  2. Populate the queues after jumping ahead in time **/
	FIN (oms_micro_sim_queue_forwardfill (qm_intf_mgmt_ptr));
	
	mu_sim_info_ptr = qm_intf_mgmt_ptr->mu_sim_info_ptr;
	
	/* Cache clock time which is the end of micro-sim interval */
	clock_time = mu_sim_info_ptr->q_clock_time;

	/* If WFQ, initialize pool variables */
	/* This is supported only if the root queue pool operates on WFQ */
	if (qm_intf_mgmt_ptr->queue_processing_scheme == OmsC_Qm_WFQ_Queuing)
		oms_qm_initialize_all_pools (qm_intf_mgmt_ptr->child_queue_pool_ptr, cur_time);
	
	/* Initialize the number of micro-sim packets to 0 */
	mu_sim_info_ptr->num_mu_sim_packets = 0;
	
	/* Pick a random_t between this_update_time and next_update_time */
	mu_sim_info_ptr->random_t = oms_micro_sim_random_time_find (
			mu_sim_info_ptr->prev_stat_update_time, 
			mu_sim_info_ptr->next_stat_update_time);
	
	/* visit each queue in the system and perform forwardfill operation */
	oms_qm_visit_all_queues (qm_intf_mgmt_ptr->child_queue_pool_ptr,
		oms_micro_sim_per_q_forwardfill, &clock_time, OPC_NIL);
	
	if ((!op_ev_valid (qm_intf_mgmt_ptr->dequeue_evhandle) &&
		qm_intf_mgmt_ptr->prev_pkt_departure_time <= clock_time) ||
		oms_buffer_pool_num_packets_get (qm_intf_mgmt_ptr->buffer_pool_handle) == 0)
		{
        /* Packet departure time is updated only if there is no */
        /* other packet currently in service.                   */

		/* Set the previous packet departure time to some value	*/
		/* greater than arrival time of newly populated packets	*/
		qm_intf_mgmt_ptr->prev_pkt_departure_time = clock_time;
		qm_intf_mgmt_ptr->processor_busy = OPC_FALSE;
		}
	

	if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
		fprintf (mu_sim_info_ptr->cvg_fptr, "\nForwardfill Operation completed\n");
	
	FOUT;
	}
	
static void
oms_micro_sim_per_q_forwardfill (OmsT_Qm_Queue_Info* updt_q_info_ptr,
	void* clock_time_ptr, Boolean* PRG_ARG_UNUSED (break_cond_ptr))
	{
	int			q_index = 0;
	int			i;	
	Packet*		pkptr = OPC_NIL;
	int			random_n = 0;
	double		insertion_time = 0.0;
	double		interarrival_time = 0.0, next_intvl_ia_time = 0.0;
	double		clock_time = 0.0;
	Ici*		ici_ptr = OPC_NIL;
	int			num_packets_to_retain, cur_q_size;
	int			num_packets_to_create = -1;
	int			num_packets_to_delete = -1;
	double		new_virtual_arrival_time = -1.0;
	Boolean		insert_ok = OPC_FALSE;
	double		enq_weight = 0.0;
	char		str1 [256];
	Boolean		finish_time_computed = OPC_FALSE;
	int			num_real_packets;
	Boolean		is_pool_wfq = OPC_FALSE;
	char		tstr [64];
	Boolean		mu_sim_trace_active = OPC_FALSE;
	
	OmsT_Qm_Pkt_Info		pk_info;	
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr = OPC_NIL;
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr = OPC_NIL;
	OmsT_Qm_Info*			qm_intf_mgmt_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool*		parent_pool_ptr = OPC_NIL;
	
	/** Function to perform forward fill of packets once the **/
	/** queue sizes of all queues have converged. Steps are  **/
	/**	  1. Deplete existing packets in the queue.		 	 **/
	/**	  2. Populate the queues after jumping ahead in time **/	
	FIN (oms_micro_sim_per_q_forwardfill (<args>));
		
	if (!updt_q_info_ptr->bgutil_active)
		FOUT;
	
	parent_pool_ptr  = updt_q_info_ptr->parent_queue_pool_ptr;	
	qm_intf_mgmt_ptr = parent_pool_ptr ->qmgmt_info_ptr;	
	mu_sim_info_ptr  = qm_intf_mgmt_ptr->mu_sim_info_ptr;		
	mu_sim_vars_ptr  = updt_q_info_ptr->mu_sim_vars_ptr;
	
	sprintf (tstr, "micro_sim_%d", qm_intf_mgmt_ptr->interface_index);
	mu_sim_trace_active = LTRACE_MICRO_SIM || op_prg_odb_ltrace_active (tstr);
	
	/* If WFQ, obtain the weight of this queue */
	if (parent_pool_ptr->queue_processing_scheme == OmsC_Qm_WFQ_Queuing)
		{
		is_pool_wfq = OPC_TRUE;
		
		(OMS_ATTRIBUTE_GET_FUNC (qm_intf_mgmt_ptr->arch_type)) 
			(parent_pool_ptr, OmsC_Qm_Weight, updt_q_info_ptr->queue_index, &enq_weight);
		}
	
	/* Initialize these temporary variables before processing a queue */
	new_virtual_arrival_time = -1.0;
	interarrival_time 		 = 0.0;
	insertion_time 			 = 0.0;
	num_packets_to_retain	 = -1;
	num_packets_to_create 	 = -1;
	num_packets_to_delete 	 = -1;
	num_real_packets 		 = 0;
	finish_time_computed     = OPC_FALSE;
	clock_time				 = *((double*)clock_time_ptr);		

	/* Find the number of packets in a queue on convergence */
	random_n = (int) mu_sim_vars_ptr->convergence_stats [RAND_Q_SIZE_ROW][RAND_Q_SIZE_COL];		

    /* Sanity check */
	if (random_n < 0)
		random_n = 0;
	
	/* Find the current number of packets in the queue */	
	cur_q_size = (int) oms_buffer_num_packets_get (updt_q_info_ptr->buffer_handle);	

	sprintf (str1, "Forwardfill [%d] queue with [%d] packets\n", 
		updt_q_info_ptr->queue_index, random_n);
	
	if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
		fprintf (mu_sim_info_ptr->cvg_fptr, str1);
		
	if (mu_sim_trace_active)
		op_prg_odb_print_major (str1, OPC_NIL);
		
	if (random_n > cur_q_size)
		{
		/* Retain all of old packets and populate the remaining with new ones */
		num_packets_to_create = random_n - cur_q_size;
		num_packets_to_retain = cur_q_size;
			
		sprintf (str1, "Creating [%d] new packets\n", num_packets_to_create);		
		if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
			fprintf (mu_sim_info_ptr->cvg_fptr, str1);
			
		if (mu_sim_trace_active)
			op_prg_odb_print_minor (str1, OPC_NIL);
		}
	else
		{
		/* Destroy the packets that are in excess */
		num_packets_to_delete = cur_q_size - random_n;
		num_packets_to_retain = random_n;
			
		sprintf (str1, "Destroying [%d] packets\n", num_packets_to_delete);		
		if (mu_sim_info_ptr->cvg_fptr != OPC_NIL)
			fprintf (mu_sim_info_ptr->cvg_fptr, str1);
			
		if (mu_sim_trace_active)
			op_prg_odb_print_minor (str1, OPC_NIL);
		}
	
	/* If the queue is not empty after forwardfill update the   */
	/* parent pool info.                                        */
	if ((num_packets_to_retain > 0) || (num_packets_to_create > 0))
		{
		if (is_pool_wfq)
			{
			/* Update active weight for WFQ. */
			parent_pool_ptr->total_active_weight += enq_weight;
			}	
		
		/* Update the queue in service. */
		parent_pool_ptr->queue_to_service = updt_q_info_ptr->queue_index; 
			
		/* Update the pool in service at the root-level */
		qm_intf_mgmt_ptr->qpool_in_service_ptr = parent_pool_ptr;
		}
	
	for (i = 0; i < num_packets_to_retain; i++)
		{
		/* Access the packet starting from head of the queue */
		pkptr = (Packet *) oms_buffer_access (updt_q_info_ptr->buffer_handle, i, OPC_NIL);			
			
		if (!op_pk_encap_flag_is_set (pkptr, OMSC_MICRO_SIM_PACKET_MARKER))
			num_real_packets ++;
			
		if (i < MU_SIM_STATE_RETENTION_LIMIT)
			{
			/* IA time and VA time are retained for the  RETENTION_LIMIT packets */
			interarrival_time = mu_sim_vars_ptr->arrival_time_array [i];
				
			if (mu_sim_vars_ptr->vat_array != OPC_NIL)
				new_virtual_arrival_time = mu_sim_vars_ptr->vat_array [i];
			}
		else if ((i == random_n - 1) && (random_n > MU_SIM_STATE_RETENTION_LIMIT))
			{
			/* IA time and VA time are retained for the  random-n packet */
			interarrival_time = mu_sim_vars_ptr->arrival_time_array [MU_SIM_STATE_RETENTION_LIMIT];
				
			if (mu_sim_vars_ptr->vat_array != OPC_NIL)
				new_virtual_arrival_time = mu_sim_vars_ptr->vat_array [MU_SIM_STATE_RETENTION_LIMIT];
			}
			
		else
			{
			interarrival_time = OMS_MU_SIM_INTERPOLATE (i+1, MU_SIM_STATE_RETENTION_LIMIT, 
				random_n, mu_sim_vars_ptr->arrival_time_array [MU_SIM_LAST_STATE_INDEX],
				mu_sim_vars_ptr->arrival_time_array [MU_SIM_STATE_RETENTION_LIMIT]);			
			
			if (mu_sim_vars_ptr->vat_array != OPC_NIL)
				new_virtual_arrival_time = OMS_MU_SIM_INTERPOLATE (i+1, MU_SIM_STATE_RETENTION_LIMIT,
					random_n, mu_sim_vars_ptr->vat_array [MU_SIM_LAST_STATE_INDEX],
					mu_sim_vars_ptr->vat_array [MU_SIM_STATE_RETENTION_LIMIT]);			
						
			}
			
		/* Start from clock_time and step back in time */			
		insertion_time = clock_time - interarrival_time;
			
		/******* Change arrival time info ********/
		ici_ptr = op_pk_ici_get (pkptr);
		op_ici_attr_set (ici_ptr, "arrival_time", insertion_time);			
		op_ici_attr_set (ici_ptr, "virtual_arrival_time", new_virtual_arrival_time);
		op_pk_ici_set (pkptr, ici_ptr);

		if (is_pool_wfq && (insertion_time > parent_pool_ptr->last_real_time))
			{
			/* Store the time of last action point before 	*/
			/* the end of micro-simulation.					*/
			parent_pool_ptr->last_real_time 	= insertion_time;
			parent_pool_ptr->last_virtual_time  = new_virtual_arrival_time;
			}				
		}
		
	/* Extract and destroy excess packets in a queue */
	if (num_packets_to_delete > 0 && cur_q_size > 0)
		{
		for (i = (cur_q_size - 1); i >= num_packets_to_retain; i--)
			{
			/* Extract the excess packets from the tail of the queue */
			pkptr = (Packet *) oms_buffer_dequeue (updt_q_info_ptr->buffer_handle, 
				i, clock_time);			

			/* Destroy the ICI and packet */
			ici_ptr = op_pk_ici_get (pkptr);
			op_ici_destroy (ici_ptr);
			op_pk_destroy (pkptr);
			}
		}
		
	/* Update the number of micro-sim packets */
	mu_sim_info_ptr->num_mu_sim_packets += 
		((num_packets_to_retain < 0) ? 0 : num_packets_to_retain) + 
		((num_packets_to_create < 0) ? 0 : num_packets_to_create) - num_real_packets;

	/* Compute packet inter-arrival time */
	next_intvl_ia_time = oms_micro_sim_interarrival_time_compute (qm_intf_mgmt_ptr, updt_q_info_ptr,
		clock_time, OPC_NIL, "Previous");
	
	/* Add extra packets to the tail of the queue only if there is non-zero routed_packet_per_sec */		
	if ((num_packets_to_create > 0) && (next_intvl_ia_time != OPC_DBL_INFINITY))
		{
		for (i = 0; i < num_packets_to_create; i++)
			{
			if (num_packets_to_retain + i < MU_SIM_STATE_RETENTION_LIMIT)					
				{
				/* IA time and VA time stored for the first RETENTION_LIMIT packets */
				interarrival_time = 
					mu_sim_vars_ptr->arrival_time_array [num_packets_to_retain + i];
				
				if (mu_sim_vars_ptr->vat_array != OPC_NIL)
					new_virtual_arrival_time = 
						mu_sim_vars_ptr->vat_array [num_packets_to_retain + i];
				}
			else if ((num_packets_to_retain + i == random_n - 1) && 
				(random_n > MU_SIM_STATE_RETENTION_LIMIT))
				{
				/* IA time and VA time stored for the random-n-th packet */
				interarrival_time = 
					mu_sim_vars_ptr->arrival_time_array [MU_SIM_STATE_RETENTION_LIMIT];
				
				if (mu_sim_vars_ptr->vat_array != OPC_NIL)
					new_virtual_arrival_time = 
						mu_sim_vars_ptr->vat_array [MU_SIM_STATE_RETENTION_LIMIT];
					
				}
			else
				{
				interarrival_time = OMS_MU_SIM_INTERPOLATE (
					num_packets_to_retain + i + 1,
					MU_SIM_STATE_RETENTION_LIMIT, 
					random_n, mu_sim_vars_ptr->arrival_time_array [MU_SIM_LAST_STATE_INDEX],
					mu_sim_vars_ptr->arrival_time_array [MU_SIM_STATE_RETENTION_LIMIT]);			
			
				if (mu_sim_vars_ptr->vat_array != OPC_NIL)
					new_virtual_arrival_time = OMS_MU_SIM_INTERPOLATE (
						num_packets_to_retain + i + 1, 
						MU_SIM_STATE_RETENTION_LIMIT,
						random_n, mu_sim_vars_ptr->vat_array [MU_SIM_LAST_STATE_INDEX],
						mu_sim_vars_ptr->vat_array [MU_SIM_STATE_RETENTION_LIMIT]);			
				}					
			
			/* Start from prevous packet's insertion time and step back in time */			
			insertion_time = clock_time - interarrival_time;
			
			/* Generate a micro-sim packet */
			pkptr = oms_micro_sim_packet_generate (updt_q_info_ptr, 
				insertion_time, clock_time);		
		
			pk_info = updt_q_info_ptr->pkt_info;
		
			ici_ptr = op_pk_ici_get (pkptr);
			op_ici_attr_set (ici_ptr, "virtual_arrival_time", new_virtual_arrival_time);
			op_pk_ici_set (pkptr, ici_ptr);				
				
			/* Enqueue the micro-sim packet */
			insert_ok = Oms_Qm_Packet_Enqueue (pkptr, qm_intf_mgmt_ptr, updt_q_info_ptr,
				pk_info, insertion_time, q_index /* not used */);	
				
			/* Update miro-sim packets counter if enqueue was unsuccessful */
			if (!insert_ok)
				mu_sim_info_ptr->num_mu_sim_packets --;
			
			if (is_pool_wfq && (insertion_time > parent_pool_ptr->last_real_time))
				{
				/* Store the time of last action point before 	*/
				/* the end of micro-simulation.					*/
				parent_pool_ptr->last_real_time 	= insertion_time;		
				parent_pool_ptr->last_virtual_time  = new_virtual_arrival_time;					
				}			
			}
		}

	/* Remove all next_pkt_arrival info elements of all flows	*/
	/* in this queue. This needs to be done as next_pkt_arrvl	*/
	/* elements are pre-computed. Once forwardfill is done, all	*/
	/* arrivals before forwardfill time becomes invalid.		*/
	oms_bgutil_arrival_info_delete (mu_sim_vars_ptr->bgutil_routed_state_ptr);

	/* Compute the packet arrival time after this micro-sim interval */		
    mu_sim_vars_ptr->next_pkt_arrival_time = clock_time + next_intvl_ia_time;

	/* Initialize snapshot information for this queue */
	oms_qm_per_q_snapshot_data_init (updt_q_info_ptr, OPC_NIL, OPC_NIL);	
	
	oms_micro_sim_statistics_fill_on_convergence (updt_q_info_ptr, clock_time);
	
	FOUT;

	}

static void
oms_micro_sim_statistics_fill_on_convergence (OmsT_Qm_Queue_Info* updt_q_info_ptr, double clock_time)
	{
	int		stat_index, ith_data, ith_update;
	List*	stat_lptr;
	int		stat_lsize = 0;
	OmsT_Qm_Stat_Value* stat_value_ptr;
	double	start_time = 0.0, end_time = 0.0, interval = 0.0;
	double	accml_sum = 0.0, fraction, update_time = 0.0;
	double	value_for_ov = 0.0;
	int		num_updates = 0;
	double	updt_interval = 0.0;
	
	/** Function to fill statistics with data points during micro-sim	**/
	/** on convergence of queue lengths. Data collected before forward	**/
	/** -fill is used for reference data.								**/
	FIN (oms_micro_sim_statistics_fill_on_convergence (OmsT_Qm_Queue_Info* updt_q_info_ptr));
	
	if (!updt_q_info_ptr->stats_regd)
		FOUT;
	
	for (stat_index = OmsC_Qm_Buffer_Queuing_Delay; stat_index <= OmsC_Qm_Traffic_Dropped_Bps; stat_index ++)
		{		
		if (!Oms_Dim_Stat_Handle_Is_Valid (updt_q_info_ptr->queue_stats [stat_index].shandle))
			continue;
		
		/* Access the list where data points have been stored */
		stat_lptr = updt_q_info_ptr->queue_stats [stat_index].value_lptr;
	
		stat_lsize = op_prg_list_size (stat_lptr);
		
		if (stat_lsize == 0)
			continue;
		
		/* reset counter */
		accml_sum = 0.0;
		
		/* Remove the data points and write them out to OV. Also	*/
		/* accumulate the sum of all stored data points.			*/
		for (ith_data = 0; ith_data < stat_lsize; ith_data ++)
			{
			stat_value_ptr = (OmsT_Qm_Stat_Value*) op_prg_list_remove (stat_lptr, OPC_LISTPOS_HEAD);
			
			Oms_Dim_Stat_Write_T (updt_q_info_ptr->queue_stats [stat_index].shandle, 
				stat_value_ptr->value, stat_value_ptr->time);

			if ((stat_index == OmsC_Qm_Traffic_Sent_Pps)||
				(stat_index == OmsC_Qm_Traffic_Sent_Bps)||
				(stat_index == OmsC_Qm_Traffic_Rcvd_Pps)||
				(stat_index == OmsC_Qm_Traffic_Rcvd_Bps))
				Oms_Dim_Stat_Write_T (updt_q_info_ptr->queue_stats [stat_index].shandle, 
					0.0, stat_value_ptr->time);
			
			/* Determine the start and end time of the stored data points */
			if (ith_data == 0)
				start_time = stat_value_ptr->time;
			
			if (ith_data == stat_lsize - 1)
				end_time = stat_value_ptr->time;
			
			/* Find the sample sum */
			accml_sum += stat_value_ptr->value;			
			
			/* Free the memory used by this storage */
			op_prg_mem_free (stat_value_ptr);
			}
		
		/* Duration when sample data points were collected */
		interval = end_time - start_time;
		
		if (interval == 0.0 || interval < 0.0)
			interval = 1.0;
		
		/* Duration for which the statistics have to be updated */
		updt_interval = clock_time - end_time;

		if (updt_interval == 0.0 || updt_interval < 0.0)
			continue;
		
		/* Number of updates required */
		num_updates = updt_interval/interval;

		/* Time for first update */
		update_time = end_time + interval;

		/* Sanitary check */
		if (update_time >= clock_time)
			continue;
		
		/* Compute sample mean */
		if (stat_index == OmsC_Qm_Buffer_Queuing_Delay)
			accml_sum = accml_sum / stat_lsize;
		
		/* Obtain a fraction of the traffic level */
		fraction = 0.05 * accml_sum;
		
		/* Now we will loop and do several stat updates which represent */
		for (ith_update = 0; ith_update < num_updates - 1; ith_update++)
			{
			/* Determine the background utilization bits to use for this update. */
			/* Obtain mean value which is uniformly distributed between 		 */
			/* mean - fraction_of_mean and mean + fraction_of_mean				 */
			if (accml_sum - fraction > 0.0)
				{
				value_for_ov  = accml_sum - fraction + op_dist_uniform (2.0 * fraction);
				}
			else
				{
				value_for_ov = accml_sum;
				}
		
			Oms_Dim_Stat_Write_T (updt_q_info_ptr->queue_stats [stat_index].shandle,
				value_for_ov, update_time);

			if ((stat_index == OmsC_Qm_Traffic_Sent_Pps)||
				(stat_index == OmsC_Qm_Traffic_Sent_Bps)||
				(stat_index == OmsC_Qm_Traffic_Rcvd_Pps)||
				(stat_index == OmsC_Qm_Traffic_Rcvd_Bps))
				Oms_Dim_Stat_Write_T (updt_q_info_ptr->queue_stats [stat_index].shandle,
					0.0, update_time);
			
			update_time += interval;
			}
		}
	
	FOUT;
	}

static double
oms_mu_sim_interpolate (double x, double xmin, double xmax, double ymin, double ymax)
	{
	double interpolated_value;
	
	FIN (oms_mu_sim_interpolate (x, xmin, xmax, ymin, ymax));
	
	interpolated_value = (((x-xmin)/(xmax-xmin)) * (ymax-ymin)) + ymin;
	
	FRET (interpolated_value);
	}
	
static double
oms_mu_sim_weighted_service_time_get (double pk_size, double service_rate, 
	double q_wt, double total_weight)
	{
	double wt_service_time;
	
	FIN (oms_mu_sim_weighted_service_time_get ());
	
	wt_service_time = (pk_size * total_weight) / (service_rate * q_wt);
	
	FRET (wt_service_time);
	}
	
OMSC_EXPORT double
oms_micro_sim_random_time_find (double low_val, double high_val)
	{
	Boolean	random_t = -1.0;
	
	FIN (oms_micro_sim_random_time_find (low_val, high_val));

	/* Compute a random time */
	random_t = low_val + op_dist_uniform (high_val - low_val);
	
	FRET (random_t);	
	}

OMSC_EXPORT double*
oms_micro_sim_snapshot_data_alloc (double PRG_ARG_UNUSED (num_t))
	{
	static Pmohandle	time_array_pmh = OPC_PMO_INVALID;
	double*				time_array_ptr = OPC_NIL;
	
	FIN (oms_micro_sim_snapshot_data_alloc (void));
	
	if (time_array_pmh == OPC_PMO_INVALID)
		{
		/* We will always allocate memory to store MU_SIM_STATE_RETENTION_LIMIT + 1	*/
		/* even if not required as it is easy for memory management.				*/
		time_array_pmh = op_prg_pmo_define ("QM Micro Sim Snapshot Data", 
			sizeof(double) * (MU_SIM_STATE_RETENTION_LIMIT + 1), 10);
		
		if (time_array_pmh == OPC_PMO_INVALID)
			oms_qm_error (
				"Unable to define Pool memory for Micro-Sim Snapshot Data", OPC_NIL);
		}
	
	time_array_ptr = (double*) op_prg_pmo_alloc (time_array_pmh);
	
	if (time_array_ptr == OPC_NIL)
		oms_qm_error (
			"Unable to allocate memory for storing Micro-Sim snapshot data", OPC_NIL);
	
	FRET (time_array_ptr);
	}

