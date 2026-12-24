/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_sw_v3.pr.c (252652 bytes, 6840 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_sw_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_sw_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include header files */
#include		<opnet.h>
#include		<ams_interfaces_v2.h>
#include		<ams_atm_interfaces_v3.h>
#include		<ams_atm_sim_attr_cache.h>
#include		<oms_pr.h>
#include		<math.h>
#include		<ams_pk_support.h>
#include    	<oms_tan.h>
#include		<oms_pipeline.h>
#include		<oms_dist_support.h>

/* Make use of the Opnet Model Support package for baseline traffic generation. */
#include 		<oms_basetraf_ext.h>

/* Make use of the Opnet Model Support package for calculating background utilization. */
#include 		<oms_bgutil.h>

/* Make use of string libraries. */
#include 		<string.h>
#include		<stdio.h>

/* IMA support package. */
#include 		<ams_atm_ima_support.h>

/* Defines for transition conditions		*/
#define	NOTIFY_COMPLETE			((ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE) && \
								 (atm_state_ptr->vp_state_configured == OPC_TRUE))

#define EVENT_STORED			(stored_event_flag == OPC_TRUE)

#define CELL_ARRIVAL			((!EVENT_STORED) && (intrpt_type == OPC_INTRPT_STRM))

#define CELL_TRANSMIT			((!EVENT_STORED) && (intrpt_type == OPC_INTRPT_SELF) && \
							 	(intrpt_code != END_FABRIC_DELAY_CODE))

#define NEIGHBOR_NOTIFY			((op_intrpt_type () == OPC_INTRPT_REMOTE) && \
							 	(op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))

#define	BEGSIM					(op_intrpt_type () == OPC_INTRPT_BEGSIM)

#define	ENDSIM					(op_intrpt_type () == OPC_INTRPT_ENDSIM)

#define	LK_TRAF					((intrpt_type == OPC_INTRPT_STRM) && \
							 	(intrpt_strm == from_tlx_stream_index))

#define	VSVD_ON					((vsvd_mode == OPC_TRUE) || (cell_destination == OPC_TRUE) || \
								(cell_source == OPC_TRUE))

#define PER_VC_QUEUE			(temp_cell_buf_ptr->per_vc_flag == OPC_FALSE)

#define	APP_TRAFFIC				((intrpt_type == OPC_INTRPT_STRM) && \
							 	(intrpt_strm == from_layer_stream_index))

#define	END_FABRIC_DELAY		((!EVENT_STORED) && (intrpt_type == OPC_INTRPT_SELF) && \
								 (intrpt_code == END_FABRIC_DELAY_CODE))

#define	ZERO_FABRIC_DELAY		((fabric_delay == 0.0) && (atm_cell_pkptr != OPC_NIL))

#define	RM_CELL					(rm_cell_flag == OPC_TRUE)

#define	SIG_CELL				((AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) || \
                                 (pt_index == AMSC_ATM_PAYLOAD_TYPE_SIGNAL))

#define	ERICA					(feedback_scheme == AMSC_ATM_FEEDBACK_ERICA)

#define	EFCI					(feedback_scheme == AMSC_ATM_FEEDBACK_EFCI)

#define	ABR_VC					((call_dsptr != OPC_NIL) && (call_dsptr->qos_desc.the_class == AMSC_QOS_CLASS_ABR))

#define ATM_CLOUD				(atm_cloud_flag == OPC_TRUE)

#define	SEND_BRM				(cell_destination && LK_TRAF && rm_cell_flag && direc)

/* Traces for debugging purposes			*/
#define LTRACE_ACTIVE			(debug_mode && 	\
								(op_prg_odb_ltrace_active ("ams") ||		\
							 	 op_prg_odb_ltrace_active ("ams_atm") ||	\
							 	 op_prg_odb_ltrace_active ("ams_atm_sw")))

#define	LTRACE_ABR_ACTIVE		(debug_mode &&	\
								(op_prg_odb_ltrace_active (debug_string) || \
								 op_prg_odb_ltrace_active ("abr_rules")))

#define	LTRACE_ERICA_ACTIVE		(debug_mode &&	\
								op_prg_odb_ltrace_active ("erica"))

#define LTRACE_CONNECT_ACTIVE 	(debug_mode &&	\
								op_prg_odb_ltrace_active ("connect"))

#define	LTRACE_GEN_ACTIVE		(debug_mode &&	\
								op_prg_odb_ltrace_active ("sw_gen_info"))

#define	LTRACE_SCHEDULER_ACTIVE	(debug_mode && \
								op_prg_odb_ltrace_active ("scheduler"))

#define LTRACE_QCO_ACTIVE (debug_mode && \
								op_prg_odb_ltrace_active ("ams_qco"))


#define INSTALL_TRACE(trace_struct)	\
	trace_struct.label_trace = LTRACE_ACTIVE;

#define LTRACE_EPDPPD           (debug_mode && (op_prg_odb_ltrace_active ("epdppd")))

/* Traces that print information about the calls	*/
/* and queuus at the end of simulation				*/
#define	CALL_INFO_PRINT			(debug_mode && op_prg_odb_ltrace_active ("call_info"))
#define	QUEUE_INFO_PRINT		(debug_mode && op_prg_odb_ltrace_active ("queue_info"))

/* Macros to track the count of logs written for cell	*/
/* loss and no EPD/PPD support for bgutil traffic. 		*/
#define IS_CELL_LOSS_LOG_WRITTEN   					(log_written & 1)
#define CELL_LOSS_LOG_WRITE_DONE					(log_written |= 1)
#define IS_NO_DROP_POLICY_FOR_BGUTIL_LOG_WRITTEN 	(log_written & 2)
#define NO_DROP_POLICY_FOR_BGUTIL_LOG_WRITE_DONE	(log_written |= 2)
 
/* Distance based calculation for delay		*/
#define DISTANCE_BASED	1E+15

/* Interrupt code for end of fabric delay	*/
#define	END_FABRIC_DELAY_CODE	100000

/* Macros to represent different dimensioned statistic groups */
#define QUEUE_DEPTH 	0
#define ALLWD_CELL_RATE 1

/* Macros to define service discipline */
#define ATM_SERVICE_SCHEME_RR			1
#define ATM_SERVICE_SCHEME_WRR			2

/* Macros to define instructions for WRR manager */
#define ATM_WRR_REASSIGN				1
#define ATM_WRR_RESET					2

/* Macro to distinguish between the dequeue schedule */
/* interrupt. If the intrpt code is offset by this   */
/* number then we have to send the BRM/ RM cell else */
/* we remove a data packet from the buffer & send it */
#define ATMC_NOT_DEQUEUE_CELL_OFFSET 	-9999
#define ATMC_DEQUEUE_CELL_OFFSET 		0
#define ATMC_CELL_OFFSET_INIT			-999

#define ATMC_VALUE_UNASSIGNED			-1.0
 
/* Macro to test for the last cell of a frame */
#define LAST_CELL       AMSC_ATM_PAYLOAD_TYPE_AAL5_MASK(pt_index) == AMSC_ATM_PAYLOAD_TYPE_DATA_EOP
#define FIRST_CELL		AMSC_ATM_PAYLOAD_TYPE_AAL5_MASK(pt_index) == AMSC_ATM_PAYLOAD_TYPE_DATA_SOP

/* Static flags for checking if there is any routed		*/
/* background utilization in this simulation.			*/
static Boolean do_bgutil;

/* Cell loss ratio global variables.		*/
AMS_ATM_CLR_STAT_EXT_DECS

/* Cell field index external declaration.	*/
AMS_ATM_CELL_FIELD_EXT_DECS

/* Static variable to check if the generic  */
/* log has been written already				*/
static Boolean			generic_log_written = OPC_FALSE;

/* Procedure declarations					*/
static void					ams_atm_sw_mod_sv_init (void);
static void					ams_atm_sw_bw_stat_handles_init (void);
static void					ams_atm_sw_initialize_stats (void);
static Packet*				ams_atm_sw_cell_arrival_handle (int, int);
static void					ams_atm_sw_obtain_abr_parameters (void);
static void					ams_atm_sw_nbr_intrpt_proc (AmsT_Neighbor_Data*, AmsT_Neighbor_Desc*, void*);
static void  				ams_atm_vp_state_init (void);
static void					ams_atm_sw_tx_ports_init (List*, Objid, int*);
static void					ams_atm_sw_receivers_verify (int *);
/* static void					ams_atm_sw_port_buffer_priority_error (char*);*/
static void					ams_atm_sw_configure (void);
static void					ams_atm_sw_ports_configure (void);
static void					ams_atm_sw_pools_initialize (OmsT_Qm_Queue_Pool*, AtmT_Port_Desc*, 
															AtmT_VP_Desc*, AmsT_QoS_Parms**);
static void					ams_atm_sw_queues_initailize (OmsT_Qm_Queue_Pool*, AtmT_Port_Desc*, 
															AtmT_VP_Desc*, AmsT_QoS_Parms**);
static OmsT_Qm_Queue_Info*	ams_atm_sw_sig_queue_find (OmsT_Qm_Queue_Pool* pool_ptr);
static AmsT_QoS_Parms*		ams_atm_sw_qos_parms_read (Objid);
static void					ams_atm_sw_reset_input_port (void);
static Compcode				ams_atm_sw_obtain_input_port (Packet*);
static void					ams_atm_sw_obtain_cell_information (Packet*);
static void					ams_atm_sw_update_input_parms (void);
/* static void					ams_atm_sw_cell_buffer_find (void);*/
static void					ams_atm_sw_cell_dequeue_schedule (double, int, double);
static Boolean				ams_atm_sw_verify_cell_source (Packet*);
static void					ams_atm_sw_compute_er (Packet*);
static void					ams_atm_sw_transmit_cell (OmsT_Qm_Queue_Info* qinfo_ptr, Packet* atm_cell_pkptr, 
														int output_port, double deq_delay, Boolean is_new_rm_cell);
static void					ams_atm_sw_transmit_cell_efficient (Packet*, double);
static void 				ams_atm_sw_transmit_bgutil_cell (Packet* bgutil_cell_pkptr, int output_port, double deq_delay);
static Boolean				ams_atm_sw_apply_abr_source_rules (void);
static void					ams_atm_sw_apply_abr_source_rules_for_all_vc (AtmT_Port_Desc* temp_pdesc_ptr, int port_num);
/* static int					ams_atm_sw_get_current_slot_number (double);*/
static int					ams_atm_sw_compute_slot_offset (double, double);
static double				ams_atm_sw_compute_slot_credit (int, double, double);
static void                 ams_atm_sw_print_qscheme_info (OmsT_Qm_Queue_Pool* mother_pool_ptr);
static Objid				ams_atm_sw_obtain_node_objid (int);
static void                 ams_atm_sw_store_call_info (void);
static void					ams_atm_sw_store_queue_info (void);
static void 				ams_atm_sw_print_call_information(void);
static int					ams_atm_sw_compute_abr_queue_length (AtmT_Port_Desc*);
static void					ams_atm_sw_execute_queue_control (AtmT_Port_Desc*);
static void					ams_atm_sw_allwd_cell_rate_stat_register_and_write (int, double);
static void					ams_atm_sw_cloud_sv_init (void);
static double				ams_atm_sw_cloud_latency_determine (double, Packet*);
static void					ams_atmsw_error (const char*, const char*, const char*);
static int*					ams_atm_sw_nbr_atm_address_find (Objid nbr_rx_objid);
static Boolean				ams_atm_sw_epd_ppd_check (void);
static void					ams_atm_sw_get_stat_annotation_string (OmsT_Qm_Queue_Info* qinfo_ptr, int port_num, char *str);
static void					ams_atm_sw_queue_stats_register (OmsT_Qm_Queue_Info *qinfo_ptr, int port_num);

#if defined (__cplusplus)
extern "C" {
#endif
static OmsT_Qm_Pkt_Info     ams_atm_sw_classifier (Packet* pkptr, OmsT_Qm_Queue_Pool** pool_pptr, int* enq_id_ptr);
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

static OmsT_Buffer_Insert 	ams_atm_sw_packet_enqueue_test (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr, Packet* pkptr, OmsT_Qm_Pkt_Info qm_pkt_info);
static Boolean				ams_atm_sw_packet_dequeue_test (OmsT_Qm_Queue_Info *qinfo_ptr);
static void					ams_atm_sw_bgutil_dequeue_schedule (Packet* pkptr, OmsT_Qm_Queue_Pool* pool_ptr, double time);
static double				ams_atm_sw_next_cell_send_time_find (Packet *pkptr, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Pool* sel_pool_ptr, int q_index);				
static void					ams_atm_sw_extract_and_send_immediate (OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Pool* pool_ptr, OmsT_Qm_Queue_Info* q_info_ptr, int queue_index, Boolean abr_vc_flag);
static void					ams_atm_sw_extract_and_send (void);

extern void					ams_atm_sw_cell_loss_log_write (int qos_class);
extern int					ams_atm_cell_count_obtain (AtmT_ATM_State*, Packet*);
extern AmsT_Traf_Contract*	ams_tm_traffic_contract_create (AmsT_Traf_Parms*);

extern double				link_delay (Objid);
extern void					ams_tm_set_efci_indicator (Packet*, OmsT_Qm_Queue_Info*);
extern void					ams_atm_port_number_mismatch_log_write (void);
extern void					ams_tm_obtain_buffer_configuration (AtmT_Port_Desc*, Objid);
extern void					ams_atm_acr_less_than_tcr_log_write (double, double);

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
	char	                   		pid_string [128]                                ;	/* State variables for frequently used internal info.  */
	Objid	                  		my_id                                           ;
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;	/* State variables for neighbor notification.  */
	List	                   		stored_event_list                               ;
	int	                    		stored_event_pending                            ;
	Objid	                  		layer_module_id                                 ;	/* Variables initialized after neighbor notification  */
	Objid	                  		tlx_module_id                                   ;
	int	                    		from_layer_stream_index                         ;
	int	                    		from_tlx_stream_index                           ;
	AtmT_ATM_State*	        		atm_state_ptr                                   ;	/* Pointer that contains all state information  */
	Boolean	                		debug_mode                                      ;	/* Debug mode indicator for trace information  */
	double	                 		fabric_delay                                    ;	/* Fabric delay value for this switch in seconds  */
	Evhandle	               		evh                                             ;	/* Generic event handle for scheduled event checking  */
	List*	                  		pkt_list                                        ;	/* List that stores packets waiting to be switched   */
	                        		                                                	/* through the switch fabric                    */
	Boolean	                		vsvd_mode                                       ;	/* Feedback scheme and VSVD mode for ABR  */
	int	                    		feedback_scheme                                 ;	/* Type of ABR feedback scheme - ERICA or EFCI  */
	OmsT_Dim_Stat_Handle	   		acr_handle[AMSC_ATM_MAX_DIMENSION_INDEX]        ;	/* Statistic handles for standard statistics  */
	Boolean	                		acr_stat_reg_status [AMSC_ATM_MAX_DIMENSION_INDEX];
	int	                    		vpi_value                                       ;	/* Cell information obtain from the ATM cell header  */
	int	                    		vci_value                                       ;
	int	                    		port_value                                      ;
	int	                    		pt_index                                        ;
	AtmT_Port_Desc*	        		pdesc_ptr                                       ;	/* Pointers for port information, VP and VC information  */
	AtmT_VP_Desc*	          		vp_ptr                                          ;
	AtmT_VC_Desc*	          		vc_ptr                                          ;
	AtmT_Port_Desc*	        		input_pdesc_ptr                                 ;	/* Input port descriptors and VP/VC information  */
	AtmT_VP_Desc*	          		input_vp_ptr                                    ;
	AtmT_VC_Desc*	          		input_vc_ptr                                    ;
	AtmT_Call_Desc*	        		call_dsptr                                      ;	/* Call description pointer  */
	Boolean	                		rm_cell_flag                                    ;	/* Flag that indicates that this is an RM cell  */
	int	                    		cell_count                                      ;	/* Cell count for compound cell mode and the buffer   */
	                        		                                                	/* where the cell belongs                      */
	int	                    		input_port                                      ;	/* Input port information for the arriving cell  */
	int	                    		input_vpi                                       ;
	int	                    		input_vci                                       ;
	Boolean	                		sim_efficiency                                  ;	/* Simulation efficiency mode  */
	AtmT_Trace_Info	        		tr_info                                         ;	/* Trace information pointer  */
	char	                   		debug_string[25]                                ;	/* String for displaying ABR port trace  */
	int	                    		direc                                           ;	/* Direction of the RM cell and CCR from the RM cell  */
	double	                 		ccr_new                                         ;
	List*	                  		call_info_lptr                                  ;
	List*	                  		queue_info_lptr                                 ;
	short int	              		log_written                                     ;	/* Flag that indicates that a log has been written  */
	                        		                                                	/* This variable tracks two logs and they are      */
	                        		                                                	/* 1. Cell Loss due to inadequate buffer &         */
	                        		                                                	/* 2. No EPD/PPD support for bgutil traffic.       */
	                        		                                                	/* It sets BIT 0 (LSB) for cell loss log and sets   */
	                        		                                                	/* BIT 1 (LSB + 1) for other log.               */
	double	                 		curr_sim_time                                   ;
	Boolean	                		acr_log_written                                 ;	/* Flag that indicates if the ACR less than TCR log has been written.  */
	double*	                		port_last_txn_end_time                          ;	/* Array of scheduled transmission times for cells in each port  */
	double	                 		cell_loss_ratio                                 ;	/* The ratio of cells discarded to the th total number of cells submitted to this cloud  */
	OmsT_Dist_Handle	       		cell_latency_dhandle                            ;	/* Distribution Handle to obtain PDF outcomes for cell latency cloud nodes  */
	Boolean	                		atm_cloud_flag                                  ;	/* A flag to indicate if the surrounding node is an ATM Cloud  */
	int	                    		clp_value                                       ;
	int	                    		call_ref_in_pkt                                 ;
	Boolean	                		record_atm_vc_shandle                           ;	/* Flag that indicates that the ATM VC Statistics Handles need to  */
	                        		                                                	/* be setup on this node.                                          */
	AtmT_Connection_Handle	 		atm_connection_handle                           ;	/* Connection handle of the current packet  */
	OmsT_Qm_Queue_Info*	    		queue_info_ptr                                  ;	/* Pointer to the Queue info struture for a given queue in the port  */
	Boolean	                		apply_ABR_rules                                 ;	/* Flag set to TRUE when the ABR rules need to be applied  */
	                        		                                                	/* but the process is busy                                 */
	Stathandle	             		cloud_cell_latency_shandle                      ;	/* Stathandles for Cloud node  */
	Stathandle	             		cloud_cells_fwd_shandle                         ;
	Stathandle	             		cloud_bits_fwd_shandle                          ;
	Stathandle	             		cloud_cells_rcvd_shandle                        ;
	Stathandle	             		cloud_bits_rcvd_shandle                         ;
	Stathandle	             		cloud_cells_dropped_shandle                     ;
	} ams_atm_sw_v3_state;

#define pid_string              		op_sv_ptr->pid_string
#define my_id                   		op_sv_ptr->my_id
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define stored_event_list       		op_sv_ptr->stored_event_list
#define stored_event_pending    		op_sv_ptr->stored_event_pending
#define layer_module_id         		op_sv_ptr->layer_module_id
#define tlx_module_id           		op_sv_ptr->tlx_module_id
#define from_layer_stream_index 		op_sv_ptr->from_layer_stream_index
#define from_tlx_stream_index   		op_sv_ptr->from_tlx_stream_index
#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define debug_mode              		op_sv_ptr->debug_mode
#define fabric_delay            		op_sv_ptr->fabric_delay
#define evh                     		op_sv_ptr->evh
#define pkt_list                		op_sv_ptr->pkt_list
#define vsvd_mode               		op_sv_ptr->vsvd_mode
#define feedback_scheme         		op_sv_ptr->feedback_scheme
#define acr_handle              		op_sv_ptr->acr_handle
#define acr_stat_reg_status     		op_sv_ptr->acr_stat_reg_status
#define vpi_value               		op_sv_ptr->vpi_value
#define vci_value               		op_sv_ptr->vci_value
#define port_value              		op_sv_ptr->port_value
#define pt_index                		op_sv_ptr->pt_index
#define pdesc_ptr               		op_sv_ptr->pdesc_ptr
#define vp_ptr                  		op_sv_ptr->vp_ptr
#define vc_ptr                  		op_sv_ptr->vc_ptr
#define input_pdesc_ptr         		op_sv_ptr->input_pdesc_ptr
#define input_vp_ptr            		op_sv_ptr->input_vp_ptr
#define input_vc_ptr            		op_sv_ptr->input_vc_ptr
#define call_dsptr              		op_sv_ptr->call_dsptr
#define rm_cell_flag            		op_sv_ptr->rm_cell_flag
#define cell_count              		op_sv_ptr->cell_count
#define input_port              		op_sv_ptr->input_port
#define input_vpi               		op_sv_ptr->input_vpi
#define input_vci               		op_sv_ptr->input_vci
#define sim_efficiency          		op_sv_ptr->sim_efficiency
#define tr_info                 		op_sv_ptr->tr_info
#define debug_string            		op_sv_ptr->debug_string
#define direc                   		op_sv_ptr->direc
#define ccr_new                 		op_sv_ptr->ccr_new
#define call_info_lptr          		op_sv_ptr->call_info_lptr
#define queue_info_lptr         		op_sv_ptr->queue_info_lptr
#define log_written             		op_sv_ptr->log_written
#define curr_sim_time           		op_sv_ptr->curr_sim_time
#define acr_log_written         		op_sv_ptr->acr_log_written
#define port_last_txn_end_time  		op_sv_ptr->port_last_txn_end_time
#define cell_loss_ratio         		op_sv_ptr->cell_loss_ratio
#define cell_latency_dhandle    		op_sv_ptr->cell_latency_dhandle
#define atm_cloud_flag          		op_sv_ptr->atm_cloud_flag
#define clp_value               		op_sv_ptr->clp_value
#define call_ref_in_pkt         		op_sv_ptr->call_ref_in_pkt
#define record_atm_vc_shandle   		op_sv_ptr->record_atm_vc_shandle
#define atm_connection_handle   		op_sv_ptr->atm_connection_handle
#define queue_info_ptr          		op_sv_ptr->queue_info_ptr
#define apply_ABR_rules         		op_sv_ptr->apply_ABR_rules
#define cloud_cell_latency_shandle		op_sv_ptr->cloud_cell_latency_shandle
#define cloud_cells_fwd_shandle 		op_sv_ptr->cloud_cells_fwd_shandle
#define cloud_bits_fwd_shandle  		op_sv_ptr->cloud_bits_fwd_shandle
#define cloud_cells_rcvd_shandle		op_sv_ptr->cloud_cells_rcvd_shandle
#define cloud_bits_rcvd_shandle 		op_sv_ptr->cloud_bits_rcvd_shandle
#define cloud_cells_dropped_shandle		op_sv_ptr->cloud_cells_dropped_shandle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_sw_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_sw_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_sw_mod_sv_init (void)
	{
	int					my_pro_id;
	
	/** This procedure initializes the state variables used	**/
	/** to keep track of the AMS module object IDs and 		**/
	/** stream indices and the other state variables.		**/
	FIN (ams_atm_sw_mod_sv_init ());
	
	/* Obtain attribute values			*/
	my_id = op_id_self ();
	
	/* Obtain process ID for ODB traces	*/
	my_pro_id = op_pro_id (op_pro_self ());

	/* Obtain the debug mode			*/
	debug_mode = op_sim_debug ();
	
	/* Set up the display string		*/
	sprintf (pid_string, "ams_atm_sw PID (%d)", my_pro_id);
		
	/* Initialize the variables			*/
	layer_module_id = OPC_OBJID_NULL;
	tlx_module_id = OPC_OBJID_NULL;
	from_layer_stream_index = -2;
	from_tlx_stream_index = -2;
                                       
	/* Trace information 				*/
	tr_info.pid_str = pid_string;
	tr_info.asptr = atm_state_ptr;

	/* Obtain the efficiency mode value	*/
	sim_efficiency = ams_atm_sim_eff_sim_attr_get (OPC_FALSE);

	/* Initialize the flag to indicate that the ACR less */
	/* than TCR condition has not been encountered		 */
	acr_log_written = OPC_FALSE;

	FOUT;
	}

static void
ams_atm_sw_bw_stat_handles_init ()
	{
	AtmT_Port_Data*					pdata_ptr = OPC_NIL;
	AtmT_Port_Desc*					port_desc_ptr = OPC_NIL;
	int								port_index;
	
	/** This function initializes the bandwidth	**/
	/** reservation statistics on every port	**/
	/** that has a connected link to it			**/
	FIN (ams_atm_sw_bw_stat_handles_init ());
	
	/* Cache a pointer to the port data for readability.	*/
	pdata_ptr = &atm_state_ptr->port_data;

	/* Loop through the ports and process each one			*/
	for (port_index = 0; port_index < pdata_ptr->port_count; port_index++)
		{
		/* Obtain the i-th port descriptor pointer			*/
		port_desc_ptr = &pdata_ptr->port_array [port_index];
		
		/* Register the bandwidth reservation statistics	*/
		/* on the link for every connected port 			*/
		ams_atm_bw_reservation_stat_handles_reg (my_id, port_desc_ptr);
		}
	
	FOUT;
	}

static void
ams_atm_sw_initialize_efficient_variables (AtmT_Port_Desc* portdesc_ptr)
	{
	Objid	next_link_objid, trans_id, trans_strm_id;
	double	prop_delay;
	char	disp_string [512];
	char	disp_string1[512];

	FIN (ams_atm_sw_initialize_efficient_variables (portdesc_ptr));

	if (!sim_efficiency)
		{
		/* Simulation Efficiency is Disabled */
		/* Set the variables to unspecified values, this port	*/
		/* should never be used									*/
		portdesc_ptr->eff_trans_info.dest_trans_id = 0;
		portdesc_ptr->eff_trans_info.dest_trans_stream = AMSC_UNSPECIFIED;
		portdesc_ptr->eff_trans_info.prop_delay = 0.0;
		}
	else
		{
		/* Simulation Efficiency is Enabled. */

		/* Determine the link delay if the packet were to go on a link */
		/* First, obtain the object ID of the link connected to this port */
		next_link_objid = oms_tan_connected_link_objid_obtain (my_id, portdesc_ptr->sw_out_stream_index [0]);
		prop_delay = oms_pipeline_prop_delay_calc (next_link_objid);
		
		/* Determine the destination module objid and stream index */
		oms_tan_destination_info_obtain (my_id, portdesc_ptr->sw_out_stream_index [0],
													&trans_id, &trans_strm_id);

		/* Store the necessary information to use with the KP		*/
		/* op_pk_deliver_delayed in subsequent cell transmissions	*/
		portdesc_ptr->eff_trans_info.dest_trans_id = trans_id;
		portdesc_ptr->eff_trans_info.dest_trans_stream = trans_strm_id;
		portdesc_ptr->eff_trans_info.prop_delay = prop_delay;

		/* Print some debugging information	*/
		if (LTRACE_ACTIVE)
			{
			sprintf (disp_string, "Efficiency Mode: Stream Index: %d, Associated translation module objid: %d", 
				portdesc_ptr->sw_out_stream_index [0], portdesc_ptr->eff_trans_info.dest_trans_id);
			sprintf (disp_string1, "Associated translation stream index: %d, Propagation delay: %f",
				portdesc_ptr->eff_trans_info.dest_trans_stream, portdesc_ptr->eff_trans_info.prop_delay);
			op_prg_odb_print_major (pid_string, disp_string, disp_string1, OPC_NIL);
			}
		}

	FOUT;
	}

static void
ams_atm_sw_initialize_stats ()
	{
	int					i;
	
	/** This functions initializes a array for 	**/
	/** every dimensioned statistic. This array	**/
	/** holds the registration status of the 	**/
	/** statistic handle for each of the stat	**/
	/** dimensions.								**/
	FIN (ams_atm_sw_initialize_stats ());

	/* Set the status of all dimensioned stats to not registered */
	for (i=0; i<AMSC_ATM_MAX_DIMENSION_INDEX; i++)
		{
		acr_stat_reg_status[i] = OPC_FALSE;
		}

	FOUT;
	}

static Packet*
ams_atm_sw_cell_arrival_handle (int intrpt_strm, int intrpt_type)
	{
	Packet* 	atm_cell_pkptr = OPC_NIL;
	char 		disp_string [128], disp_string1 [128];

	/** This function obtains necessary information from an **/
	/** incoming cell to the switch.						**/
    FIN (ams_atm_sw_cell_arrival_handle (int intrpt_strm, int intrpt_type));

	/* Obtain the cell from the interrupt stream	*/
	atm_cell_pkptr = op_pk_get (intrpt_strm);
	if (atm_cell_pkptr == OPC_NIL)
	{
	ams_atmsw_error ("Unable to get ATM cell from input stream.", 
		OPC_NIL, OPC_NIL);
	}

	/* Initialize input parameters to an unspecified*/
	/* value. If this is traffic coming from the	*/
	/* link, these values will be assigned 			*/
	/* appropriately								*/
	input_port = AMSC_UNSPECIFIED;
	input_vpi = AMSC_UNSPECIFIED;
	input_vci = AMSC_UNSPECIFIED;
	
	/* Reset the ATM VC Statistic Handles flag	*/
	record_atm_vc_shandle = OPC_FALSE;

	/* Obtain the input port information if the		*/
	/* cell is arriving from the translation 		*/
	/* module. Note that a cell coming from the ATM	*/
	/* layer module will not have any input port	*/
	if (LK_TRAF)
		{
		if (ams_atm_sw_obtain_input_port (atm_cell_pkptr) == OPC_COMPCODE_FAILURE)
			{
			ams_atmsw_error ("Input port parameters unspecified within cell", OPC_NIL, OPC_NIL);
			}
		}

	/* Obtain information from the cell and store	*/
	/* this information in state variables for use	*/
	/* throughout this event						*/
	ams_atm_sw_obtain_cell_information (atm_cell_pkptr);

	/* Print some debugging information				*/
	if (LTRACE_ACTIVE)
		{
		sprintf (disp_string, "(Output Port, Output VPI, Output VCI): (%d %d %d)", 
					port_value, vpi_value, vci_value);

		/* Format a string for printing purposes	*/
		if (input_port == AMSC_UNSPECIFIED)
			{
			strcpy (disp_string1, "(Input Port, Input VPI, Input VCI): Unspecified");
			}
		else
			{
			sprintf (disp_string1, "(Input Port, Input VPI, Input VCI): (%d %d %d)", 
				input_port, input_vpi, input_vci);
			}

		op_prg_odb_print_major (pid_string, "CELL has arrived at the switching module", 
			disp_string, disp_string1, OPC_NIL);
		}	
	FRET (atm_cell_pkptr);
    }

static void
ams_atm_sw_obtain_abr_parameters ()
	{
	Objid					abr_compid;
	Objid					child_id;

	/** This function obtains the switch ABR parameters 	**/
	FIN (ams_atm_sw_obtain_abr_parameters ());

	/* Obtain the object ID of the compound attribute		*/
	op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "ABR Feedback Scheme", &abr_compid);
	if (abr_compid == OPC_OBJID_INVALID)
		{
		ams_atmsw_error ("Unable to obtain switch ABR parameters", OPC_NIL, OPC_NIL);
		}

	/* Obtain the child attribute that include the feedback	*/
	/* scheme and the VSVD mode								*/
	child_id = op_topo_child (abr_compid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Feedback Scheme", &feedback_scheme);
	op_ima_obj_attr_get (child_id, "VSVD", &vsvd_mode);

	FOUT;
	}

static void
ams_atm_sw_nbr_intrpt_proc (AmsT_Neighbor_Data* ndata_ptr, AmsT_Neighbor_Desc* ndesc_ptr, 
	void* PRG_ARG_UNUSED(state_ptr))
	{
	AmsT_Neighbor_Verify_Desc	vdesc;
		
	/** This procedure handles a neighbor notification event in an AMS	**/
	/** ATM sw specific manner.  It determines the neighbor's object	**/
	/** ID and type, and verifies that there are a correct number of 	**/
	/** interconnections.												**/
	FIN (ams_atm_sw_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type.									*/
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_ATM_LAYER:
			{
			/* Build the verify desc data structure.					*/
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &layer_module_id;
			vdesc.mod_name 		= "ATM Switch";
			vdesc.nbr_name 		= "ATM Layer";
			vdesc.nbr_type 		= AMSC_MTYPE_ATM_LAYER;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_layer_stream_index;
			vdesc.to_nbr_strm_cnt 			= 0;
			vdesc.to_nbr_strm_index_ptr 	= OPC_NIL;

			/* Verify that the neighbor has the correct characteristics	*/
			ams_neighbor_verify (&vdesc);

			/* Obtain the pointer to the ATM state from the temporary	*/
			/* data pointer stored in the neighbor data.				*/
			atm_state_ptr = (AtmT_ATM_State*) ndata_ptr->temp_data_ptr;

			/* Configure the ATM VP state, if this process has heard 	*/
			/* from both the layer and translation modules.				*/
			if (tlx_module_id != OPC_OBJID_NULL)
				ams_atm_vp_state_init ();

			break;
			}

		case AMSC_MTYPE_ATM_XLATE:
			{
			/* Build the verify desc data structure.					*/
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &tlx_module_id;
			vdesc.mod_name 		= "ATM Switch";
			vdesc.nbr_name 		= "ATM Translation";
			vdesc.nbr_type 		= AMSC_MTYPE_ATM_XLATE;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_tlx_stream_index;
			vdesc.to_nbr_strm_cnt 			= 0;
			vdesc.to_nbr_strm_index_ptr 	= OPC_NIL;

			/* Verify that the neighbor has the correct characteristics	*/
			ams_neighbor_verify (&vdesc);

			/* Configure the ATM VP state, if this process has heard 	*/
			/* from both the layer and translation modules.				*/
			if (layer_module_id != OPC_OBJID_NULL)
				ams_atm_vp_state_init ();

			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification.				*/
			op_sim_end ("Process received a neighbor notification from a module",
				"of an unexpected type.  Simulation terminated.", OPC_NIL, OPC_NIL);

			break;
			}
		}

	/* If all of the neighbors have checked in, verify that all of the 	*/
	/* required module types have been located.  If not, then issue		*/
	/* an error message and exit the simulation.						*/
	if (ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)
		{
		if ((layer_module_id == OPC_OBJID_NULL) || (tlx_module_id == OPC_OBJID_NULL))
			{
			/* At least one of the required module types is missing.	*/
			/* Issue error message.										*/
			op_sim_end ("Process did not receive neighbor notifications from",
				"all required module types, which are AMSC_MTYPE_ATM_LAYER",
				"and AMSC_MTYPE_ATM_XLATE.  Simulation terminated.", OPC_NIL); 
			}
 		}

	FOUT;
	}


static void
ams_atm_vp_state_init ()
	{
	int					i;
	int					pttx_count;
	Objid				pttx_objid;
	List				port_list;
	int					link_count;
	int					port_count;
	char				err_str0 [128], err_str1 [128], err_str2 [128];
	int					incoming_simplink_count = 0, outgoing_simplink_count = 0;

	/** This procedure allocates and initializes the VP and VC	**/
	/** data structures that are used to keep track of the		**/
	/** VP links and channels, and VC channels.					**/
	FIN (ams_atm_vp_state_init ())

	/* Verify that all of the receivers are properly setup		*/
	/* and set the "ECC threshold" to 1.0 for all receivers.	*/
	/* This is a requirement for the ATM and AAL bit error 		*/
	/* handling code to be effective.							*/
	/* Also initialize AtmT_Strm_Port_Map ds. 					*/
	ams_atm_sw_receivers_verify (&incoming_simplink_count);

	/* Initialize the temporary list of port data structs.		*/
	op_prg_list_init (&port_list);

	/* Determine how may point-to-point transmitters are		*/
	/* attached to the ATM module and loop through them,		*/
	/* setting up a port for each valid transmitter.			*/
	pttx_count = op_topo_assoc_count (my_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX);
	for (i = 0; i < pttx_count; i++)
		{
		/* Obtain the i-th pttx object ID.						*/
		pttx_objid = op_topo_assoc (my_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, i);

		/* Determine if there is a link attached to the tx.		*/
		link_count = op_topo_assoc_count (pttx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
		if (link_count > 0)
			{
			/* The transmitter may support one port.			*/
			/* Process the transmitter.							*/
			ams_atm_sw_tx_ports_init (&port_list, pttx_objid, &outgoing_simplink_count);
			}
		}

	if (incoming_simplink_count != outgoing_simplink_count)
		{
		op_ima_obj_attr_get (op_topo_parent (my_id), "name", err_str1);
		sprintf (err_str2, "Node (%s) has detected a configuration error", err_str1);
		strcpy (err_str0, "There is a mismatch in number of incoming/outgoing simplex links");
		op_sim_end (err_str2, err_str0, OPC_NIL, OPC_NIL);
		}

	if (((incoming_simplink_count > 0) || (outgoing_simplink_count > 0)) && !generic_log_written)
		{
		/* Log a generic message notifying that the physical	*/
		/* port numbers might not match with the ATM port 		*/
		/* numbers												*/
		ams_atm_port_number_mismatch_log_write ();
		generic_log_written = OPC_TRUE;
		}

	/* Compact the list of port data structures into an array	*/
	/* port data structures. If the port desc list is empty, 	*/
	/* don't do any allocations.								*/
	port_count = op_prg_list_size (&port_list);
	atm_state_ptr->port_data.port_count = port_count;
	if (port_count == 0)
		{
		atm_state_ptr->port_data.port_array = OPC_NIL;
		}
	else
		{
		/* Allocate the dynamic array of port desc entries. 	*/
		atm_state_ptr->port_data.port_array = (AtmT_Port_Desc*) 
			ams_mem_alloc (port_count * sizeof (AtmT_Port_Desc));
	
		/* Transfer the temporary list into the array.			*/
		for (i = 0; i < port_count; i++)
			{
			op_prg_mem_copy (op_prg_list_access (&port_list, i), 
				&(atm_state_ptr->port_data.port_array [i]), sizeof (AtmT_Port_Desc));
			}
		}

	/* Deallocate the temporary list contents.					*/
	op_prg_list_free (&port_list);

	/* Configure the general switch parameters					*/
	ams_atm_sw_configure ();

	/* Configure each port										*/
	ams_atm_sw_ports_configure ();

	/* Configure the ATM Translation module in-stream to port	*/
	/* number map now that all of the required information is	*/
	/* available.												*/
	ams_atm_stream_port_map_configure (atm_state_ptr, atm_state_ptr->atm_params_child_objid);

	/* Note that the VP information is updated.					*/
	atm_state_ptr->vp_state_configured = OPC_TRUE;

	/* The VP/VC initialization is complete.					*/
	FOUT;
	}


static void
ams_atm_sw_receivers_verify (int* incoming_simplink_count_ptr)
	{
	int					i;
	int					link_count;
	int					ptrx_count;
	int					max_stream_index = -1;
	int					stream_index;
	Objid				ptrx_objid;
	Objid				link_objid;
	Objid				stream_objid;
	char				err_str0 [128];
	char				err_str1 [128];

	/** This procedure loops through the receivers and verifies **/
	/** that each one has the minimum receiver requirements for	**/
	/** ATM: if connected to a duplex link, check if it has		**/
	/** 2 transmitters and 2 receivers attached to it. The		**/
	/** instream to port number mapping data structure will 	**/
	/** initialized.											**/
	FIN (ams_atm_sw_receivers_verify (<args>));

	/* Determine how may point-to-point receivers are		*/
	/* attached to the ATM module and loop through them.	*/
	ptrx_count = op_topo_assoc_count (tlx_module_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTRX);
	for (i = 0; i < ptrx_count; i++)
		{
		/* Obtain the i-th ptrx object ID.					*/
		ptrx_objid = op_topo_assoc (tlx_module_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTRX, i);

		/* Determine if there is a link attached to the rx.	*/
		/* If not, then just ignore the receiver.			*/
		link_count = op_topo_assoc_count (ptrx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK);
		if (link_count > 0)
			{
			/* Note: Only minimal checks are performed here. Others 	*/
			/* requirements are verified when the assoc. transmitter is */
			/* verified.												*/

			/* Obtain the link's object ID. 							*/
			link_objid = op_topo_assoc (ptrx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK, 0);
		
			/* If the link is duplex perform certain basic checks.		*/
			if (op_id_to_type (link_objid) == OPC_OBJTYPE_LKDUP)
				{
				/* Verify that there are two transmitters and two receivers	*/
				/* attached to the link.  If not, issue an error message 	*/
				/* and terminate the simulation.							*/
				if ((op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_XMIT) != 2) ||
					(op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_RECV) != 2))
					{
					/* The link type must have two transmitters and 		*/
					/* receivers.  Issue an error and terminate the 		*/
					/* simulation.											*/
					op_ima_obj_attr_get (link_objid, "name", err_str1);
					sprintf (err_str0, "Duplex link (%s) is not connected to two transmitters and receivers.", err_str1);
					op_sim_end (err_str0, "Duplex point-to-point links must be connected to two transmitters", "and receivers to function as ATM links.", "");
					}
				}
			else
				(* incoming_simplink_count_ptr) ++;

			/* Obtain the stream's in-stream index. 					*/
			stream_objid = op_topo_connect (ptrx_objid, tlx_module_id, OPC_OBJTYPE_STRM, 0);
			op_ima_obj_attr_get (stream_objid, "dest stream", &stream_index);

			/* Determine if this is the highest stream index yet. 		*/
			if (max_stream_index < stream_index)
				max_stream_index = stream_index;
			}
		}

	/* Initialize the instream to port map data array. 					*/
	atm_state_ptr->in_stream_map.stream_count = max_stream_index + 1;
	atm_state_ptr->in_stream_map.port_array = 
		ams_atm_stream_port_map_array_create (max_stream_index + 1);
	
	/* Allocate memory for the port name map array */
	atm_state_ptr->in_stream_map.port_name_array =
		(char**) ams_atm_port_name_map_array_create (max_stream_index + 1);

	FOUT;
	}

#if 0
static void
ams_atm_sw_port_buffer_priority_error (char* priority_string)
	{
	char	disp_string [512];

	/** This procedure prints an error message and exits the	**/
	/** simulation.												**/
	FIN (ams_atm_sw_port_buffer_priority_error (priority_string));

	/* The attribute value does not have the correct format. 	*/
	/* Issue an error message and exit the simulation.			*/
	sprintf (disp_string, "Priority scheme attribute does not have a valid value (%s).",
		priority_string);
	op_sim_end (disp_string, "The buffer priority scheme attribute must be round-robin", 
		OPC_NIL, OPC_NIL);

	FOUT;
	}
#endif

static void
ams_atm_sw_tx_ports_init (List* port_list_ptr, Objid pttx_objid, int* outgoing_simplink_count_ptr)
	{
	char					err_str0 [128];
	char					err_str1 [128], err_str2 [128];
	Objid					link_objid, ptrx_objid0, ptrx_objid1, ptrx_objid;
	AtmT_Port_Desc			*port_desc_ptr = OPC_NIL, *temp_port_desc_ptr = OPC_NIL;
	int						i, j, ch_count, nbr_simplink_count;
	int						aggregation_token;
	Objid					stream_objid;
	Objid					node_objid0, node_objid1, nbr_node_objid;
	Objid 					nbr_ptrx_objid, simplink_objid;
	Boolean					rx_already_used = OPC_FALSE;

	/* This variable is to do a early detect of mismatch in number of */
	/* incoming/outgoing simplex links								  */
	Boolean					incoming_simplink_present = OPC_FALSE;	
	int*					nbr_atm_address_ptr = OPC_NIL;
	
	/** This procedure creates and initializes a port descriptor	**/
	/** data structure for each channel that corresponds to a port.	**/
	/** If there is an error in the configuration, an error message	**/
	/** will be displayed and the simulation terminated.			**/
	/** There is a one-channel limitation per transmitter and 		**/
	/** and receiver.  If this were to change, then multiple ports	**/
	/** could exist per transmitter.  Therefore, the port is added	**/
	/** to the list, rather than returned as would be sufficient 	**/
	/** now.														**/
	FIN (ams_atm_sw_tx_ports_init (port_list_ptr, pttx_objid, outgoing_simplink_count_ptr));

	/* For the transmitter, 											*/
	/* 1.  Obtain the link's object ID.									*/
	/* 2.  Check if the link is duplex.									*/
	/* 		2a.  Verify that there are two tx's and two rx's attached	*/
	/*           to the link.											*/
	/* 		2b.  Verify that the rx's are in different nodes.			*/
	/* 		2c.  Verify that there is a rx attached to link in node.	*/
	/* 3.  Check if the outgoing link is simplex						*/
	/*		3a.  Verify if there is corresponding incoming link from	*/
	/*			 the same neighbor node.								*/
	/* 4.  Verify that the rx is attached to the translation			*/
	/*      module.														*/
	/* 5.  Verify that tx and rx support only one channel.				*/
	/* 6.  Allocate and initialize port ds for the channel.				*/
	/* 7.  Initialize the cell buffers.									*/
	/* 8.  Put each port ds in the port list.							*/

	/* Obtain the link's object ID.								*/
	link_objid = op_topo_assoc (pttx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);

	/* Check if the link is duplex.								*/
	if (op_id_to_type (link_objid) == OPC_OBJTYPE_LKDUP)
		{
		/* Verify that there are two transmitters and two receivers	*/
		/* attached to the link.  If not, issue an error message 	*/
		/* and terminate the simulation.							*/
		if ((op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_XMIT) != 2) ||
			(op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_RECV) != 2))
			{
			/* The link type must have two transmitters and 		*/
			/* receivers.  Issue an error and terminate the 		*/
			/* simulation.											*/
			op_ima_obj_attr_get (link_objid, "name", err_str1);
			sprintf (err_str0, "Duplex link (%s) is not connected to two transmitters and receivers.", err_str1);
			op_sim_end (err_str0, "Duplex point-to-point links must be connected to two transmitters", 
				"and receivers to function as ATM links.", "");
			}

		/* Obtain the receiver object IDs.							*/
		ptrx_objid0 = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_RECV, 0);
		ptrx_objid1 = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_RECV, 1);
	
		/* Verify that the receivers are in different nodes.		*/
		node_objid0 = op_topo_parent (ptrx_objid0);
		node_objid1 = op_topo_parent (ptrx_objid1);
		if (node_objid0 == node_objid1)
			{
			/* The receivers are in the same node. Issue error		*/
			/* message and terminate simulation.					*/
			op_ima_obj_attr_get (link_objid, "name", err_str1);
			sprintf (err_str0, "Duplex link (%s) has both receivers in the same node.", err_str1);
			op_sim_end (err_str0, "The receivers must be in different nodes.", "", "");
			}

		/* Determine which one is in the same node as the transmitter, 	*/
		/* and note which node is the neighbor.							*/
		if (node_objid0 == op_topo_parent (pttx_objid))
			{
			ptrx_objid 		= ptrx_objid0;
			nbr_node_objid 	= node_objid1;
			
			/* Determine neighbor node's ATM address */
			nbr_atm_address_ptr = ams_atm_sw_nbr_atm_address_find (ptrx_objid1);
			
			if (nbr_atm_address_ptr == OPC_NIL)
				FOUT;
			}
		else 
			{
			ptrx_objid 		= ptrx_objid1;
			nbr_node_objid 	= node_objid0;
			
			/* Determine neighbor node's ATM address */
			nbr_atm_address_ptr = ams_atm_sw_nbr_atm_address_find (ptrx_objid0);

			if (nbr_atm_address_ptr == OPC_NIL)
				FOUT;
			}
		}

	else
		/* The link is simplex										*/
		{
	
		/* Increment the number of outgoing simplex links			*/
		(*outgoing_simplink_count_ptr) ++;

		/* 1. Walk to the neighbor node.							*/
		/* 2. Loop through each one of the neighbor's outgoing  	*/
		/*    simplex links.										*/
		/* 3. Capture the link that brings back to this node    	*/
		/* 4. Get the local node RX objid and use it in Port DS 	*/

		/* Get the RX objid of the neighbor node					*/
		nbr_ptrx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_RECV, 0);

		/* Determine neighbor node's ATM address */
		nbr_atm_address_ptr = ams_atm_sw_nbr_atm_address_find (nbr_ptrx_objid);

		if (nbr_atm_address_ptr == OPC_NIL)
			FOUT;
		
		/* Get the node objid of the neighbor node					*/
		nbr_node_objid = op_topo_parent (nbr_ptrx_objid);

		/* Loop through all the simplex links and then walk back    */
		/* to get the local node's RX objid							*/
		nbr_simplink_count  = op_topo_assoc_count (nbr_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKSIMP);

		for (i=0; i < nbr_simplink_count; i++)
			{
			/* Get the link objid 									*/
			simplink_objid = op_topo_assoc (nbr_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKSIMP, i);

			/* The following operation is performed from the		*/
			/* neighbor node.										*/
			/* Get the RX objid on the other side of the link. By   */
			/* doing this we are trying to get the RX objid in the	*/
			/* local node to pair it with the TX objid 				*/
			ptrx_objid     = op_topo_assoc (simplink_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_RECV, 0);

			/* If there is a valid RX and if it is housed in the 	*/
			/* local node, break the loop as the search has ended.	*/
			if ((ptrx_objid != OPC_OBJID_INVALID) && (op_topo_parent(ptrx_objid) == op_topo_parent(my_id)))
				{

				/* Check all the receiver modules if it is already	*/
				/* assigned to some other port						*/
				for (j=0; j < op_prg_list_size (port_list_ptr); j++)
					{
					rx_already_used    = OPC_FALSE;
					temp_port_desc_ptr = (AtmT_Port_Desc *) op_prg_list_access (port_list_ptr, j);
					if (temp_port_desc_ptr->ptrx_id [0] == ptrx_objid)
						{
						rx_already_used = OPC_TRUE;
						break;
						}
					}

				if (!rx_already_used)
					{
					/* As the receiver module is not yet used		*/
					/* it can be paired with the transmitter module	*/
					incoming_simplink_present = OPC_TRUE;	

					break;
					}
				}

			}

		/* There should be an incoming link for every outgoing link */
		if (incoming_simplink_present == OPC_FALSE)
			{
			op_ima_obj_attr_get (op_topo_parent (my_id), "name", err_str1);
			sprintf (err_str2, "Node (%s) has no incoming link for few outgoing links", err_str1);
			strcpy (err_str0, "Simplex links should be paired between nodes.");
			op_sim_end (err_str2, err_str0, OPC_NIL, OPC_NIL);
			}

			
		}

	/* Verify that the receiver is attached to the trans. module	*/
	if (op_topo_assoc (ptrx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_QPS, 0) != tlx_module_id)
		{
		/* The receiver is not attached to the ATM Translation 		*/
		/* module.  Issue error message and terminate simulation.	*/
		op_ima_obj_attr_get (ptrx_objid, "name", err_str1);
		sprintf (err_str0, "Point-to-point receiver (%s) is not attached to the ATM Translation,", err_str1);
		op_sim_end (err_str0, "module, which is required for ATM receivers.", "", "");
		}

	/* Verify that the transmitter and receiver support only 	*/
	/* one channel.												*/
	op_ima_obj_attr_get (pttx_objid, "channel count", &ch_count);
	if (ch_count != 1)
		{
		/* The incorrect number of channels are supported.		*/
		/* Issue error message and terminate simulation.		*/
		op_ima_obj_attr_get (pttx_objid, "name", err_str1);
		sprintf (err_str0, "Point-to-point transmitter (%s) does not support exactly one channel,", err_str1);
		op_sim_end (err_str0, "which must be the case for ATM transmitters.", "", "");
		}

	op_ima_obj_attr_get (ptrx_objid, "channel count", &ch_count);
	if (ch_count != 1)
		{
		/* The incorrect number of channels are supported.		*/
		/* Issue error message and terminate simulation.		*/
		op_ima_obj_attr_get (ptrx_objid, "name", err_str1);
		sprintf (err_str0, "Point-to-point receiver (%s) does not support exactly one channel,", err_str1);
		op_sim_end (err_str0, "which must be the case for ATM receivers.", "", "");
		}
	
	op_ima_obj_attr_get (link_objid, "Aggregation Token", &aggregation_token);

	/* Allocate port desc and verify allocation.				*/
	port_desc_ptr = (AtmT_Port_Desc*) ams_mem_alloc (sizeof (AtmT_Port_Desc));
	
	/* Set object IDs in port desc.								*/
	port_desc_ptr->node_id 				= nbr_node_objid;

	/* We have to dynamically allocate the following variable for they are now dynamic arrays. */
	port_desc_ptr->link_id 		= (Objid*) op_prg_mem_alloc (sizeof (Objid));
	port_desc_ptr->pttx_id 		= (Objid*) op_prg_mem_alloc (sizeof (Objid));
	port_desc_ptr->ptrx_id		= (Objid*) op_prg_mem_alloc (sizeof (Objid));
	port_desc_ptr->trans_in_stream_index = (int*) op_prg_mem_alloc (sizeof (int));
	port_desc_ptr->sw_out_stream_index = (int*) op_prg_mem_alloc (sizeof (int));
	
	port_desc_ptr->atm_link_static_util_shandle = (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle));	
	port_desc_ptr->atm_link_static_util_shandle_mbps = (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle));	

	for (i=0; i < 5; i++)
		{
		port_desc_ptr->atm_link_static_qos_class_util_shandle [i] = (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle));	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps [i] = (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle));	
		}
	
	port_desc_ptr->link_id [0] 			= link_objid;
	port_desc_ptr->pttx_id [0] 			= pttx_objid;
	port_desc_ptr->ptrx_id [0]			= ptrx_objid;
	port_desc_ptr->aggregation_token 	= aggregation_token;

	/* From the outset check if the port is facing a statically failed link. */
	/* Save the result within the port description data structure. 			 */
	op_ima_obj_attr_get (link_objid, "condition", &(port_desc_ptr->initial_link_condition)); 
	
	/* Initialize VP data structures.							*/
	port_desc_ptr->vp_data.avail_vp_count 	= 0;
	port_desc_ptr->vp_data.vp_count 		= 0;
	port_desc_ptr->vp_data.vp_array 		= OPC_NIL;

	port_desc_ptr->nbr_atm_address_ptr		= nbr_atm_address_ptr ;	
	port_desc_ptr->next_node_order			= AMSC_ATM_NEXT_NODE_ORDER_UNSET;
	
	/* Obtain stream IDs and indices.							*/
	stream_objid = op_topo_connect (ptrx_objid, tlx_module_id, OPC_OBJTYPE_STRM, 0);
	op_ima_obj_attr_get (stream_objid, "dest stream", &port_desc_ptr->trans_in_stream_index [0]);
	stream_objid = op_topo_connect (my_id, pttx_objid, OPC_OBJTYPE_STRM, 0);
	op_ima_obj_attr_get (stream_objid, "src stream", &port_desc_ptr->sw_out_stream_index [0]);

	/* The port ID of the port. This is the external port		*/
	/* that is as seen by the users.							*/
	port_desc_ptr->port_id				=	port_desc_ptr->sw_out_stream_index [0];

	/* Get the ATM Transmission Efficiency Related Parameters */
	/* and store them in the port description data structure, */
	/* if simulation efficiency is enabled. If disables store */
	/* unspecified values in these parameters				  */
	ams_atm_sw_initialize_efficient_variables (port_desc_ptr);
	
	/* Obtain the switch buffer configuration	*/
	ams_tm_obtain_buffer_configuration (port_desc_ptr, atm_state_ptr->atm_params_child_objid);
	
	if (LTRACE_ATM_QOS)
		ams_atm_sw_print_qscheme_info (port_desc_ptr->qm_info->child_queue_pool_ptr);
			
	/* Initialize the IMA related member variables. */
	port_desc_ptr->logical_port = OPC_FALSE;
			 
	/* Insert the port into the list.							*/
	op_prg_list_insert (port_list_ptr, port_desc_ptr, OPC_LISTPOS_HEAD);

	FOUT;
	}


static void
ams_atm_sw_configure (void)
	{
	double				switching_speed;
	Objid				proc_parms_objid, proc_parms_child_objid;
	
	/** Configuring/Intializing the general switch parameters	**/
	FIN (ams_atm_sw_configure (void))

	/* Obtain the switching speed		*/
	op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "Processing Parameters", &proc_parms_objid);
	proc_parms_child_objid = op_topo_child (proc_parms_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (proc_parms_child_objid, "Switching Speed", &switching_speed);

	/* If the switching speed is not	*/
	/* set to any value, assign the 	*/
	/* fabric delay to be zero			*/
	if (switching_speed == AMSC_UNSPECIFIED)
		{
		fabric_delay = 0.0;
		}
	else
		{
		/* The fabric delay is the inverse 	*/
		/* of the switching speed			*/
		fabric_delay = 1/switching_speed;
		}
		
	/* Verify that the delay is greater	*/
	/* than or equal to 0.0				*/
	if (fabric_delay < 0.0)
		{
		ams_atmsw_error ("Fabric delay must be greater or equal to zero", OPC_NIL, OPC_NIL);
		}
	
	/* Read in the switch information on Max number of calls 	*/
	/* that can be switched through this device					*/
	op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "Connection Limit", &(atm_state_ptr->max_call_count));
	
	/* Obtain the necessary ABR parameters					*/
	ams_atm_sw_obtain_abr_parameters ();

	FOUT;
	}


static void
ams_atm_sw_ports_configure ()
	{
	AtmT_Port_Data*					pdata_ptr;
	AtmT_Port_Desc*					port_desc_ptr = OPC_NIL;
	AtmT_VP_Desc*					vp_desc_ptr = OPC_NIL;
	int								port_index;
	Objid							port_conf_table, port_conf_objid;
	Objid							qos_parms_objid, qos_parms_child_id;
	Objid							parms_objid, child_objid;
	double							sigvp_data_rate;
	AmsT_QoS_Parms*					sig_qos_parms_ptr = OPC_NIL;
	AmsT_QoS_Parms**				qos_parms_aptr;
	AmsT_Traf_Parms*				traf_parms_ptr = OPC_NIL;
	AmsT_Traf_Contract*				traf_con_ptr = OPC_NIL;
	AmsT_Traf_Contract*				temp_traf_con_ptr = OPC_NIL;
	AtmT_QoS_Level*					qos_level_ptr = OPC_NIL;
	double							cost;
	OmsT_Qm_Queue_Pool              *mother_pool_ptr = OPC_NIL;
	
	/** This procedure configures the ports, which includes setting **/
	/** the data rates on the transmitters and receivers, as well	**/
	/** as configuring the static VPCs on the link.				 	**/
	FIN (ams_atm_sw_ports_configure ());

	/* Cache a pointer to the port data for readability.	*/
	pdata_ptr = &atm_state_ptr->port_data;
	
	/* Check the ATM Port Configuration corresponding to this port */
	op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "Per-Port Configuration", &port_conf_table);
	
	/* Configure logical ports first. */
	ams_atm_ima_ports_grp_configure (pdata_ptr, port_conf_table);

	/* Loop through the ports and process each one			*/
	for (port_index = 0; port_index < pdata_ptr->port_count; port_index++)
		{
		/* Obtain the i-th port descriptor pointer			*/
		port_desc_ptr = &pdata_ptr->port_array [port_index];

		/* There is a port configuration entry available for this port read it in */
		port_conf_objid = op_topo_child (port_conf_table, OPC_OBJTYPE_GENERIC, port_desc_ptr->port_id);
		
		/* Compute the signaling VP data rate from the peak	*/
		/* cell rate (PCR) and the ATM cell size.				*/
		sigvp_data_rate = (AMSC_ATM_SIGVP_PCR * port_desc_ptr->total_bandwidth / 100);

		/* Set the port's bandwidth fields. Note that the static 	*/
		/* VPs are assumed to be symmetrical in allocated bandwidth	*/
		/* in terms of in versus out directions from port's	point	*/
		/* of view.													*/
		port_desc_ptr->avail_bandwidth_in	= port_desc_ptr->total_bandwidth - (sigvp_data_rate);
		port_desc_ptr->avail_bandwidth_out	= port_desc_ptr->total_bandwidth - (sigvp_data_rate);
		
		/* Initialize the total shared bandwidth and available		*/
		/* shared bandwidth to the link data rate					*/
		port_desc_ptr->total_shared_bandwidth = port_desc_ptr->total_bandwidth - (sigvp_data_rate);
		port_desc_ptr->avail_shared_bandwidth = port_desc_ptr->total_bandwidth - (sigvp_data_rate);

		/* Set the cell transmission delay field of the port, which	*/
		/* is the inverse of the data rate.							*/
		port_desc_ptr->cell_tx_delay = (double) AMSC_ATM_CELL_SIZE / port_desc_ptr->total_bandwidth;

		/* Intialize cost									*/
		cost = port_desc_ptr->admin_cost;

		/* Create and initialize the VP. VP=0 is created now as it  */
		/* is needed for the signaling channels. More VPs will be 	*/
		/* later on													*/
		ams_atm_vp_elements_add (port_desc_ptr, 1);

		/* Initialize the signaling VP (VP = 0)					*/
		port_desc_ptr->vp_data.avail_vp_count--;
		vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [0];
		vp_desc_ptr->status = AMSC_VP_IN_USE;
		
		/* Changing the available bandwdith on VPI 0 to be same 	*/
		/* as port. Now all the new SVCs are going to be allocated 	*/
		/* from the VPI 0 and the VPI 1 could be a valid PVP		*/
		vp_desc_ptr->total_bandwidth = port_desc_ptr->total_bandwidth;
		vp_desc_ptr->avail_bandwidth = port_desc_ptr->total_bandwidth - sigvp_data_rate;
		vp_desc_ptr->cost = cost;
		vp_desc_ptr->vp_switched = OPC_FALSE;
		vp_desc_ptr->qos_desc.the_class = AMSC_QOS_CLASS_CBR; /* Just an initialization value */
		
		/* Read in the QoS Parameters for the port for each category	*/
		/* Get the ID for the QOS Parameters for the ports				*/
		op_ima_obj_attr_get (port_conf_objid, "QoS Parameters", &qos_parms_objid);
		qos_parms_child_id = op_topo_child (qos_parms_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/** Read the attributes for each category	**/
		qos_parms_aptr = (AmsT_QoS_Parms**) op_prg_mem_alloc (AMSC_QOS_CLASS_COUNT * sizeof (AmsT_QoS_Parms*));
		
		/* Read the CBR QoS Parameters	*/
		op_ima_obj_attr_get (qos_parms_child_id, "CBR", &parms_objid);
		child_objid = op_topo_child (parms_objid, OPC_OBJTYPE_GENERIC, 0);
		qos_parms_aptr [AMSC_QUEUE_TYPE_CBR] = ams_atm_sw_qos_parms_read (child_objid);
		
		/* Read the rt-VBR QoS Parameters	*/
		op_ima_obj_attr_get (qos_parms_child_id, "RT-VBR", &parms_objid);
		child_objid = op_topo_child (parms_objid, OPC_OBJTYPE_GENERIC, 0);
		qos_parms_aptr [AMSC_QUEUE_TYPE_RT_VBR] = ams_atm_sw_qos_parms_read (child_objid);
		
		/* Read the nrt-VBR QoS Parameters	*/
		op_ima_obj_attr_get (qos_parms_child_id, "NRT-VBR", &parms_objid);
		child_objid = op_topo_child (parms_objid, OPC_OBJTYPE_GENERIC, 0);
		qos_parms_aptr [AMSC_QUEUE_TYPE_NRT_VBR] = ams_atm_sw_qos_parms_read (child_objid);
		
		/* Read the ABR QoS Parameters	*/
		op_ima_obj_attr_get (qos_parms_child_id, "ABR", &parms_objid);
		child_objid = op_topo_child (parms_objid, OPC_OBJTYPE_GENERIC, 0);
		qos_parms_aptr [AMSC_QUEUE_TYPE_ABR] = ams_atm_sw_qos_parms_read (child_objid);
		
		/* Read the UBR QoS Parameters	*/
		op_ima_obj_attr_get (qos_parms_child_id, "UBR", &parms_objid);
		child_objid = op_topo_child (parms_objid, OPC_OBJTYPE_GENERIC, 0);
		qos_parms_aptr [AMSC_QUEUE_TYPE_UBR] = ams_atm_sw_qos_parms_read (child_objid);
		
		/* Create and install the QoS levels required for the 	*/
		/* signaling channel. This will make sure that the sig	*/
		/* channels are always setup							*/
		qos_level_ptr = (AtmT_QoS_Level*) op_prg_mem_alloc (sizeof (AtmT_QoS_Level));
		
		/* We need to do a hack here where we set the queue to	*/
		/* be a data queue for allocation of BW. After 			*/
		/* allocation of BW, the queue is set back to be a		*/
		/* signaling queue. This is done since the function		*/
		/* ams_tm_find_level_match () does omits signaling 		*/
		/* queues when doing a QoS Level match.					*/
		qos_level_ptr->cell_buffer_no = AMSC_DATA_QUEUE;
		qos_level_ptr->qinfo_ptr = ams_atm_sw_sig_queue_find (port_desc_ptr->qm_info->child_queue_pool_ptr);
		qos_level_ptr->queue_type = AMSC_DATA_QUEUE;
		
		qos_level_ptr->qos_class = AMSC_QOS_CLASS_CBR;
		qos_level_ptr->max_avail_bw = sigvp_data_rate;
		qos_level_ptr->max_alloc_bw = sigvp_data_rate;
		qos_level_ptr->min_guaran_bw = 0;
		qos_level_ptr->min_guaran_avail_bw = 0;
		qos_level_ptr->shared_bw_ptr = OPC_NIL;
		qos_level_ptr->oversub_factor = 1.0; /* No oversubscription for the signaling queue	*/
		qos_level_ptr->bandwidth_allocation = AtmC_Fixed_Allocation;
		
		/* Create a QoS parameter structure for the signaling VP */
		sig_qos_parms_ptr = (AmsT_QoS_Parms*) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
		sig_qos_parms_ptr->in_ppCDV = sig_qos_parms_ptr->out_ppCDV = 0;
		sig_qos_parms_ptr->in_maxCTD = sig_qos_parms_ptr->out_maxCTD = 0;
		sig_qos_parms_ptr->in_CLR = sig_qos_parms_ptr->out_CLR = 0;
		qos_level_ptr->qos_parms_ptr = sig_qos_parms_ptr;

		/* Create a traffic parameter structure for signaling */
		traf_parms_ptr = (AmsT_Traf_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));
		traf_parms_ptr->in_pcr = traf_parms_ptr->out_pcr = 
			(AMSC_ATM_SIGVC_PCR_SIGNAL * port_desc_ptr->total_bandwidth/100) / AMSC_ATM_CELL_SIZE;
		traf_con_ptr = (AmsT_Traf_Contract*) ams_tm_traffic_contract_create (traf_parms_ptr);
		op_prg_mem_free (traf_parms_ptr);
		
		/* Copy the traffic contract								*/
		/* These control channels will be installed later on in this*/
		/* function													*/
		temp_traf_con_ptr = ams_tm_traffic_contract_copy (traf_con_ptr);

		/* Obtain the size of the existing list and save the current*/
		/* index for future searches. This will speed up the search	*/
		/* in case of many per VC buffers							*/
		qos_level_ptr->list_index = AMSC_QUEUE_TYPE_SIGNALING;

		/* Insert the completed level within the array		*/
		vp_desc_ptr->qos_level_aptr [AMSC_QUEUE_TYPE_SIGNALING] = qos_level_ptr;
		
		/* Install this control channel traffic contract in port	*/
		/* descriptor. This traffic contract will be used when		*/
		/* building the control connections.						*/
		port_desc_ptr->sigc_traf_con_ptr = temp_traf_con_ptr;

		/* Install the signaling channel							*/
		ams_atm_vp_vc_alloc (atm_state_ptr, port_index, AMSC_ATM_SIGVP_VPI, 
			AMSC_ATM_SIGVC_VCI_SIGNAL, vp_desc_ptr->qos_desc.the_class, traf_con_ptr, sig_qos_parms_ptr, OPC_FALSE);

		/* Change the traffic contract PCR for creating a routing VC*/
		traf_con_ptr->calling_ctd.src_traf_desc.pcr = traf_con_ptr->called_ctd.src_traf_desc.pcr =
			(AMSC_ATM_SIGVC_PCR_ROUTE * port_desc_ptr->total_bandwidth / 100) / AMSC_ATM_CELL_SIZE;

		/* Install the routing channel								*/
		ams_atm_vp_vc_alloc (atm_state_ptr, port_index, AMSC_ATM_SIGVP_VPI, 
			AMSC_ATM_SIGVC_VCI_ROUTE, vp_desc_ptr->qos_desc.the_class, traf_con_ptr, sig_qos_parms_ptr, OPC_FALSE);
		
		/* Set the queue to be a signaling queue	*/
		qos_level_ptr->cell_buffer_no = AMSC_SIGNALLING_QUEUE;
		qos_level_ptr->queue_type = AMSC_SIGNALLING_QUEUE;

		/* Deallocate the traffic contract pointer					*/
		op_prg_mem_free (traf_con_ptr);

		/* Cache the mother pool pointer                            */
		mother_pool_ptr = port_desc_ptr->qm_info->child_queue_pool_ptr;
		
		/* Initailize all queues in all sub-pools recursively		*/
		ams_atm_sw_pools_initialize (mother_pool_ptr, port_desc_ptr, vp_desc_ptr, qos_parms_aptr);
		
		/* Free the array of pointers	*/
		op_prg_mem_free (qos_parms_aptr);

  		/* Move onto the next port	*/
		}
	
	FOUT;
	}


static void
ams_atm_sw_pools_initialize (OmsT_Qm_Queue_Pool* pool_ptr, AtmT_Port_Desc* port_desc_ptr, 
							AtmT_VP_Desc* vp_desc_ptr, AmsT_QoS_Parms** qos_parms_aptr)
	{
	int						num_pools, p_index;
	OmsT_Qm_Queue_Pool*		sub_pool_ptr = OPC_NIL;
		
	/** Initailize all queues within each sub-pool to	**/
	/** the main mother pool. This function is called	**/
	/** recursively till all queues within each sub		**/
	/** pool is initailized and the QoS Levels set		**/
	FIN (ams_atm_sw_pools_initialize (<args>));
	
	/* Determine the number of sub-pools in this pool	*/
	if (pool_ptr->queue_pool_parray != OPC_NIL)
		{
		/* There are sub-pools in this pool. Get the number of  */
		/* sub-pools to determine the number of queues in each	*/
		num_pools = pool_ptr->attributes_ptr->no_queues;
		
		/* Go on to install the user configured QoS  */
		/* port levels on this						 */
		for (p_index = 0; p_index < num_pools; p_index++)
			{
			/* There are subpools, get the subpool pointer       */
			sub_pool_ptr = pool_ptr->queue_pool_parray [p_index];
			
			/* Initialize each sub-pool within the parent pool	*/
			ams_atm_sw_pools_initialize (sub_pool_ptr,  port_desc_ptr, vp_desc_ptr, qos_parms_aptr);
			}
		}
	else
		{
		/* There are no more sub-pools within this pool	*/
		/* Initialize the queues within this pool		*/
		ams_atm_sw_queues_initailize (pool_ptr, port_desc_ptr, vp_desc_ptr, qos_parms_aptr);
		}
	
	FOUT;
	}


static void	
ams_atm_sw_queues_initailize (OmsT_Qm_Queue_Pool* pool_ptr, AtmT_Port_Desc* port_desc_ptr, 
							AtmT_VP_Desc* vp_desc_ptr, AmsT_QoS_Parms** qos_parms_aptr)
	{
	int								num_queues, q_index, qtype;
	AtmT_QoS_Level*					qos_level_ptr = OPC_NIL;
	AtmT_Queue_Configuration*		queue_config_ptr = OPC_NIL;
	OmsT_Qm_Queue_Info*				qinfo_ptr = OPC_NIL;
	
	/** This function initializes the queues within	**/
	/** each sub-pool setting its QoS Level info	**/
	FIN (ams_atm_sw_queues_initailize (<args>));
	
	/* Get the number of queues for this pool         */
	num_queues = pool_ptr->attributes_ptr->no_queues;
	
	/* For the subpool which contain per VC queues			 */
	if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
		{
		/* Since there are no queues at this point of time,  */
		/* therefore, the number is set to 1                 */
		num_queues = 1;	
		}
	
	/* For each and every queue in that subpool configure    */
	/* the qos level                                         */
	for (q_index = 0; q_index < num_queues; q_index++)
		{
		/* Cache the queue configuration pointer             */
		if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
			{
			/* This is a per VC sub pool                     */ 
			queue_config_ptr = (AtmT_Queue_Configuration*) pool_ptr->attributes_ptr->queue_configuration[0];

			/* No queues are associated with the sub pool.    */
			/* Set this pointer to be a null pointer          */					
			qinfo_ptr = OPC_NIL;
					
			qtype = AMSC_PER_VC_QUEUE;
			}
		else
			{
			/* This is not a per VC sub pool                 */ 
			queue_config_ptr = (AtmT_Queue_Configuration*) pool_ptr->attributes_ptr->queue_configuration[q_index];
			
			/* Don't configure it for the signaling queue        */
			if (queue_config_ptr->queue_label == AMSC_SIGNALLING_QUEUE)
				continue;
					
			/* Queues are associated with the per class pool  */
			/* or sub pool.                                    */
			qinfo_ptr = pool_ptr->queue_info_parray[q_index];
					
			qtype = AMSC_PER_CLASS_QUEUE;
			}
		
		/* Allocate memory for storing QoS Level info */
		qos_level_ptr	= (AtmT_QoS_Level*) op_prg_mem_alloc (sizeof (AtmT_QoS_Level));
				
		/* Set values in the QoS Level data structure */
		qos_level_ptr->cell_buffer_no	= queue_config_ptr->queue_label;
		qos_level_ptr->qinfo_ptr 		= qinfo_ptr;
		qos_level_ptr->queue_type		= qtype;
		qos_level_ptr->qos_class		= queue_config_ptr->the_class;

		/* The maximum available bandwidth and allocated	*/
		/* bandwidth are converted from percentages to 		*/
		/* actual values in Mbps							*/
		qos_level_ptr->max_avail_bw		= queue_config_ptr->max_alloc_bw * port_desc_ptr->avail_bandwidth_out/100;
		qos_level_ptr->max_alloc_bw 	= queue_config_ptr->max_alloc_bw * port_desc_ptr->avail_bandwidth_out/100;
							
		/* The ABR capacity is summed up if the class is ABR*/
		if (qos_level_ptr->qos_class == AMSC_QOS_CLASS_ABR)
			{
			port_desc_ptr->abr_capacity = port_desc_ptr->abr_capacity + (qos_level_ptr->max_alloc_bw/AMSC_ATM_CELL_SIZE);
					
			port_desc_ptr->least_slot_offset = ATMC_CELL_OFFSET_INIT;
			}
				
		/* Ensure that the ABR capacity does not exceed the	*/
		/* link bandwidth									*/
		if (port_desc_ptr->abr_capacity > port_desc_ptr->avail_bandwidth_out)
			{
			port_desc_ptr->abr_capacity = port_desc_ptr->avail_bandwidth_out;
			}

		/* The allocated and available values of the minimum*/
		/* guaranteed bandwidth are converted from			*/
		/* percentages to real values in Mbps				*/
		qos_level_ptr->min_guaran_bw 	= queue_config_ptr->min_guaran_bw * port_desc_ptr->avail_bandwidth_out/100;
		qos_level_ptr->min_guaran_avail_bw = queue_config_ptr->min_guaran_bw * port_desc_ptr->avail_bandwidth_out/100;
		qos_level_ptr->oversub_factor = queue_config_ptr->oversub_factor;
		qos_level_ptr->bandwidth_allocation = queue_config_ptr->bandwidth_allocation;
				
		/* Set the available and allocated shared bandwidth	*/
		/* pool based on the queue partitions				*/
		if (qos_level_ptr->qos_class == AMSC_QOS_CLASS_CBR)
			{
			port_desc_ptr->total_shared_bandwidth -= qos_level_ptr->max_avail_bw;
			port_desc_ptr->avail_shared_bandwidth -= qos_level_ptr->max_avail_bw;
			}
		else
			{
			port_desc_ptr->total_shared_bandwidth -= qos_level_ptr->min_guaran_bw;
			port_desc_ptr->avail_shared_bandwidth -= qos_level_ptr->min_guaran_bw;
			}
				
		/* Set the pointer to the shared bandwidth on the port	*/
		qos_level_ptr->shared_bw_ptr 	= &(port_desc_ptr->avail_shared_bandwidth);

		/* Obtain the size of the existing list and save the current*/
		/* index for future searches. This will speed up the search	*/
		/* in case of many per VC buffers							*/
		qos_level_ptr->list_index = queue_config_ptr->the_class;
				
		/* Set the QoS Parameters	*/
		qos_level_ptr->qos_parms_ptr = qos_parms_aptr [queue_config_ptr->the_class];

		/* Insert the completed level within the list		*/
		vp_desc_ptr->qos_level_aptr [queue_config_ptr->the_class] = qos_level_ptr;
		}
		
	FOUT;
	}


static OmsT_Qm_Queue_Info*
ams_atm_sw_sig_queue_find (OmsT_Qm_Queue_Pool* pool_ptr)
	{
	OmsT_Qm_Queue_Info*		qinfo_ptr = OPC_NIL;
	
	/** The signaling queue will always be	**/
	/** the first queue in the first 		**/
	/** innermost sub-pool (there are no 	**/
	/** more sub-pools within this pool)	**/
	FIN (ams_atm_sw_sig_queue_find (<args>));

	if (pool_ptr->queue_pool_parray != OPC_NIL)
		qinfo_ptr = ams_atm_sw_sig_queue_find (pool_ptr->queue_pool_parray [0]);
	else
		qinfo_ptr = pool_ptr->queue_info_parray [0];

	FRET (qinfo_ptr);
	}


static AmsT_QoS_Parms*
ams_atm_sw_qos_parms_read (Objid qos_category_child_objid)
	{
	AmsT_QoS_Parms*		qos_parms_ptr = OPC_NIL;
	double				ppcdv, maxctd, clr;
	
	/** This function read the QoS Parameters	**/
	/** attribute for each category				**/
	FIN (ams_atm_sw_qos_parms_read (<args));
	
	qos_parms_ptr = (AmsT_QoS_Parms*) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
	op_ima_obj_attr_get (qos_category_child_objid, "ppCDV", &ppcdv);
	op_ima_obj_attr_get (qos_category_child_objid, "maxCTD", &maxctd);
	op_ima_obj_attr_get (qos_category_child_objid, "CLR", &clr);
	
	qos_parms_ptr->in_ppCDV     = ppcdv  * 0.001;
	qos_parms_ptr->out_ppCDV    = ppcdv  * 0.001;
	qos_parms_ptr->in_maxCTD 	= maxctd * 0.001;
	qos_parms_ptr->out_maxCTD   = maxctd * 0.001;
	qos_parms_ptr->in_CLR 	    = clr;
	qos_parms_ptr->out_CLR 	    = clr;
	
	FRET (qos_parms_ptr);
	}


static void
ams_atm_sw_reset_input_port (void)
	{
	/** This function resets the input	**/
	/** information regarding the cell	**/
	FIN (ams_atm_sw_reset_input_information (void));
	
	input_pdesc_ptr = OPC_NIL;
	input_vp_ptr = OPC_NIL;
	input_vc_ptr = OPC_NIL;
	
	FOUT;
	}


static Compcode
ams_atm_sw_obtain_input_port (Packet* atm_cell_pkptr)
	{
	AtmT_Cell_Header_Fields*	atm_cell_fd_ptr = OPC_NIL;

	/** This function obtains the input port from	**/
	/** within the cell if the cell is arriving		**/
	/** from the translation module					**/
	FIN (ams_atm_sw_obtain_input_port (atm_cell_pkptr));

	/* Re-initialize the pointers					*/
	input_pdesc_ptr	= OPC_NIL;
	input_vp_ptr 	= OPC_NIL;
	input_vc_ptr 	= OPC_NIL;
	
	/* Obtain the input parameters set by the		*/
	/* translation module							*/
	op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_fd_ptr);
	input_vpi = atm_cell_fd_ptr->input_VPI;
	input_vci = atm_cell_fd_ptr->input_VCI;
	input_port = atm_cell_fd_ptr->input_Port;

	/* Verify the validity of the input parameters	*/
	if ((input_port == AMSC_UNSPECIFIED)	|| 
		(input_vpi == AMSC_UNSPECIFIED)		||
		(input_vci == AMSC_UNSPECIFIED))
		{
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Obtain the input port parameters 			*/
	input_pdesc_ptr = &atm_state_ptr->port_data.port_array [input_port];
	input_vp_ptr = &input_pdesc_ptr->vp_data.vp_array [input_vpi];
	input_vc_ptr = input_vp_ptr->vc_array [input_vci];

	/* Verify the input port parameters				*/
	if ((input_pdesc_ptr == OPC_NIL)	||
		(input_vp_ptr == OPC_NIL)		||
		(input_vc_ptr == OPC_NIL))
		{
		FRET (OPC_COMPCODE_FAILURE);
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

static void
ams_atm_sw_obtain_cell_information (Packet* atm_cell_pkptr)
	{
	Packet*						payload_pkptr = OPC_NIL;
	AtmT_Frame_Fields*			pk_fd_ptr = OPC_NIL;
	AtmT_Cell_Header_Fields*	atm_cell_fd_ptr = OPC_NIL;

	/** This function obtains fields from the ATM	**/
	/** cell and store relevant port and call 		**/
	/** structures as state variables so that they	**/
	/** can be accessed easily throughput the event	**/
	/** in various functions						**/
	FIN (ams_atm_sw_obtain_cell_information ());

	/* Obtain the port, VPI and VCI from the cell	*/
	op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_fd_ptr);
	port_value 	= atm_cell_fd_ptr->port;
	vpi_value	= atm_cell_fd_ptr->VPI;
	vci_value	= atm_cell_fd_ptr->VCI;
	pt_index 	= atm_cell_fd_ptr->PT;
	clp_value   = atm_cell_fd_ptr->CLP;
	call_ref_in_pkt = atm_cell_fd_ptr->call_ref;
	
	/* Obtain the payload packet.	*/
	op_pk_nfd_get (atm_cell_pkptr, "payload", &payload_pkptr);

	/* Initialize the RM cell indicator				*/
	rm_cell_flag = OPC_FALSE;

	/* If the payload is not NIL, obtain its format	*/
	if (payload_pkptr != OPC_NIL)
		{
		/* If the payload is an RM cell, set the	*/
		/* RM cell indicator to TRUE				*/
		if (pt_index & AMSC_ATM_RM)
			rm_cell_flag = OPC_TRUE;
		}

	/* Obtain the direction if this is an RM cell	*/
	if (rm_cell_flag)
		{
		op_pk_nfd_access (payload_pkptr, "fields", &pk_fd_ptr);
		direc = pk_fd_ptr->DIR;
		ccr_new = pk_fd_ptr->CCR;
		}

	/* Set the payload back in the packet			*/
	op_pk_nfd_set (atm_cell_pkptr, "payload", payload_pkptr);

	/* Determine how many cells this represents		*/
	cell_count = ams_atm_cell_count_obtain (atm_state_ptr, atm_cell_pkptr);
	
	
	/* If this not a signaling cell, obtain the 	*/
	/* port and call information					*/
	if (!SIG_CELL)
		{
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
		vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
		vc_ptr = vp_ptr->vc_array [vci_value];
		call_dsptr = vc_ptr->call_desc_ptr;
		atm_connection_handle = vc_ptr->connection_handle;
		}
	else
		{
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
		vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
		vc_ptr = vp_ptr->vc_array [vci_value];

		/* The call descriptor is NIL 				*/
		call_dsptr = OPC_NIL;
		atm_connection_handle = OPC_NIL;
		}

	/* Verify the generic pointer values, Note that	*/
	/* the call description may be NIL for 			*/
	/* signaling cells								*/
	if ((pdesc_ptr == OPC_NIL)	||
		(vp_ptr == OPC_NIL)		||
		(vc_ptr == OPC_NIL))
		{
		ams_atmsw_error ("Invalid output port parameters, output pointers are NIL", 
			OPC_NIL, OPC_NIL);
		}
	
	/* Set the cell buffer pointer to NIL		*/
	queue_info_ptr = OPC_NIL;
	
	/* Do not write any statistics	*/
	/* for signaling cells			*/
	if (SIG_CELL)
		FOUT;
	
	/* Invalid pointers	*/
	if ((input_vc_ptr == OPC_NIL) || (vc_ptr == OPC_NIL) ||
		(input_vc_ptr->call_desc_ptr == OPC_NIL) || (vc_ptr->call_desc_ptr == OPC_NIL))
		{
		FOUT;
		}
	
	if (((input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVC) ||
			(input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVP)) && 
			((vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVC) ||
			(vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVP)))
		{
		/* Set the outgoing connection call ref in the packet header	*/
		/* if the incoming connection is a hard PVx and the outgoing 	*/
		/* connection is a soft PVx.									*/
		atm_cell_fd_ptr->call_ref = call_dsptr->call_ref;
		record_atm_vc_shandle = OPC_TRUE;
		}
	else if (((input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVC) ||
				(input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVP)) && 
				((vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVC) ||
				(vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVP)))
		{
		/* Set the outgoing connection call ref in the packet header	*/
		/* if the incoming connection is a soft PVx and the outgoing 	*/
		/* connection is a hard PVx.									*/
		atm_cell_fd_ptr->call_ref = call_dsptr->call_ref;
		record_atm_vc_shandle = OPC_TRUE;
		}

	FOUT;
	}

static void
ams_atm_sw_update_input_parms ()
	{
	int					interval_id;
	int					vp_count, vc_count;
	int					i,j, k;
	AtmT_VP_Desc*		temp_vp_ptr = OPC_NIL;
	AtmT_VC_Desc*		temp_vc_ptr = OPC_NIL;
	AtmT_Port_Desc*		temp_pdesc_ptr = OPC_NIL;
	char	disp_string [512];

	/** This function updates the input rate and	**/
	/** sets the VC active flag. These parameters	**/
	/** will be used later by the feedback schemes	**/
	/** to compute the explicit rate feedback value	**/
	FIN (ams_atm_sw_update_input_parms ());

	/* Obtain the current averaging interval	*/
	interval_id = curr_sim_time / AMSC_AVG_INTVL;

	/* Print some debugging information			*/
	if (LTRACE_ERICA_ACTIVE)
		{
		sprintf (disp_string, "Interval ID %d (Port, VPI, VCI): (%d %d %d)",
			interval_id, port_value, vpi_value, vci_value);
		op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
		}

	/* If the current interval is greater than	*/
	/* the previous interval, this is a new 	*/
	/* interval. Parameters accumulated for the	*/
	/* previous interval are summed up and		*/
	/* reinitialized to begin a new collection	*/
	if (interval_id > pdesc_ptr->current_interval)
		{		
		for (k=0; k<atm_state_ptr->port_data.port_count; k++)
			{
			/* Obtain the port description of the K'th port	*/
			temp_pdesc_ptr = &atm_state_ptr->port_data.port_array[k];

			/* If the queue control option is ON, compute	*/
			/* the total ABR queue length for this port		*/
			/* Check this against the target queue length 	*/
			/* and reduce the ABR capacity accordingly		*/
			if (AMSC_ATM_QCO_OPTION)
				{
				ams_atm_sw_execute_queue_control (temp_pdesc_ptr);
				}
			
			/* Assign the totals to the previous interval	*/
			/* variables and initialize the current interval*/
			/* parameters to zero to initiate a new start	*/
			temp_pdesc_ptr->prev_no_active_sources	= temp_pdesc_ptr->no_active_abr_sources;
			temp_pdesc_ptr->no_active_abr_sources	= 0;
			temp_pdesc_ptr->prev_no_cells_input		= temp_pdesc_ptr->no_abr_cells_input;
			temp_pdesc_ptr->no_abr_cells_input		= 0;
			temp_pdesc_ptr->current_interval		= interval_id;
			
			/* Calculate load factor							*/
			temp_pdesc_ptr->prev_load_factor = 
				(temp_pdesc_ptr->prev_no_cells_input / AMSC_AVG_INTVL)/(AMSC_TARGET_UTIL *temp_pdesc_ptr->abr_capacity);

			/* Calculate fairshare for each VC					*/
			if (temp_pdesc_ptr->prev_no_active_sources == 0)
				{
				temp_pdesc_ptr->prev_fairshare = AMSC_TARGET_UTIL * temp_pdesc_ptr->abr_capacity;
				}
			else
				{
				temp_pdesc_ptr->prev_fairshare = 
					AMSC_TARGET_UTIL * temp_pdesc_ptr->abr_capacity/temp_pdesc_ptr->prev_no_active_sources;
				}

			temp_pdesc_ptr->prev_maxERprevious		= temp_pdesc_ptr->prev_maxERcurrent;
			temp_pdesc_ptr->prev_maxERcurrent		= temp_pdesc_ptr->prev_fairshare;

			/* Each VC has a flag that indicates whether it	*/
			/* was active in a particular interval. Reset	*/
			/* all the active flags since this is a new 	*/
			/* interval										*/

			/* Obtain the total number of VP's				*/
			vp_count = temp_pdesc_ptr->vp_data.vp_count;

			/* For each VP, obtain the number of VC's. Loop	*/
			/* each VC and reset its active status flag		*/
			for (i=0; i<vp_count; i++)
				{
				/* Obtain the VP pointer					*/
				temp_vp_ptr = &temp_pdesc_ptr->vp_data.vp_array[i];

				/* Obtain the VC count						*/
				vc_count = temp_vp_ptr->vc_count;

				for (j=0; j<vc_count; j++)
					{
					/* Obtain the VC pointer				*/
					temp_vc_ptr = temp_vp_ptr->vc_array [j];
					/* If the flag was set to active, reset	*/
					/* it to indicate that the VC is now	*/
					/* inactive								*/
					if ((temp_vc_ptr->abr_parms != OPC_NIL) && (temp_vc_ptr->abr_parms->vc_active))
						{
						/* Set the active status flag to FALSE 	*/
						temp_vc_ptr->abr_parms->vc_active = OPC_FALSE;
						
						/* Set the ER calculated flag to FALSE	*/
						temp_vc_ptr->abr_parms->er_calculated = OPC_FALSE;

						/* Print some debugging information		*/
						if (LTRACE_ERICA_ACTIVE)
							{
							sprintf (disp_string, "Resetting active flag for (Port, VPI, VCI) : (%d %d %d)",
								k, i, j);
							op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
							}
						}
					}
				}
			}

		/* Print some debugging information					*/
		if (LTRACE_ERICA_ACTIVE)
			{
			sprintf (disp_string, "Previous interval-->active sources: %d, cells input: %d",
				temp_pdesc_ptr->prev_no_active_sources, temp_pdesc_ptr->prev_no_cells_input);
			op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
			}
		}

	/* Obtain the input port pointer, VP pointer and VC	*/
	/* pointer											*/
	temp_pdesc_ptr = &atm_state_ptr->port_data.port_array[port_value];
	temp_vp_ptr = &temp_pdesc_ptr->vp_data.vp_array[vpi_value];
	temp_vc_ptr = temp_vp_ptr->vc_array [vci_value];

	/* The averaging interval has not changes			*/
	/* If the VC was not seen before, mark it as active */
	/* and increment number of active ABR sources 		*/
	if (!temp_vc_ptr->abr_parms->vc_active)
		{
		temp_vc_ptr->abr_parms->vc_active = OPC_TRUE;
		temp_pdesc_ptr->no_active_abr_sources ++;
		
		}
		
	/* Increment number of cells input					*/
	temp_pdesc_ptr->no_abr_cells_input ++;

	/* Print some debugging information					*/
	if (LTRACE_ERICA_ACTIVE)
		{
		sprintf (disp_string, "Number of active sources: %d, cells input: %d",
			 temp_pdesc_ptr->no_active_abr_sources, temp_pdesc_ptr->no_abr_cells_input);
		op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
		}

	FOUT;
	}

static void
ams_atm_sw_execute_queue_control (AtmT_Port_Desc* temp_pdesc_ptr)
	{
	int			target_queue_length;
	int			current_queue_length;
	double		reduced_cap1, reduced_cap2;
	char	disp_string [512];

	/** This function executes the queue control option	**/
	/** based on the queue length for all ABR queues	**/
	FIN (ams_atm_sw_execute_queue_control ());

	/* Obtain the current queue length of all 	*/
	/* the ABR queues on this port				*/
	current_queue_length = ams_atm_sw_compute_abr_queue_length (temp_pdesc_ptr);

	/* Compute the target queue length based on	*/
	/* the current ABR capacity					*/
	target_queue_length = AMSC_QCO_T0 * temp_pdesc_ptr->abr_capacity;

	/* Print some debugging information			*/
	if (LTRACE_QCO_ACTIVE)
		{
		sprintf (disp_string, "Current queue length: %d, Target queue length %d",
			current_queue_length, target_queue_length);
		op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
		}

	/* If the current queue length is greater 	*/
	/* than the target queue length, reduce the	*/
	/* ABR capacity								*/
	if (current_queue_length > target_queue_length)
		{
		/* Print some debugging information			*/
		if (LTRACE_QCO_ACTIVE)
			{
			sprintf (disp_string, "Original ABR capacity: %f", temp_pdesc_ptr->abr_capacity);
			op_prg_odb_print_minor (disp_string, OPC_NIL);
			}

		reduced_cap1 = temp_pdesc_ptr->abr_capacity * AMSC_QCO_QDLF;

		reduced_cap2 = temp_pdesc_ptr->abr_capacity * 
			((AMSC_QCO_a*target_queue_length)/(((AMSC_QCO_a - 1) *current_queue_length) + target_queue_length));

		if (reduced_cap1 > reduced_cap2)
			temp_pdesc_ptr->abr_capacity = reduced_cap1;
		else
			temp_pdesc_ptr->abr_capacity = reduced_cap2;

		/* Print some debugging information			*/
		if (LTRACE_QCO_ACTIVE)
			{
			sprintf (disp_string, "Final ABR capacity: %f", temp_pdesc_ptr->abr_capacity);
			op_prg_odb_print_minor (disp_string, OPC_NIL);
			}

		}
	else
		{
		/* Print some debugging information			*/
		if (LTRACE_QCO_ACTIVE)
			{
			sprintf (disp_string, "Original ABR capacity: %f", temp_pdesc_ptr->abr_capacity);
			op_prg_odb_print_minor (disp_string, OPC_NIL);
			}

		reduced_cap1 = temp_pdesc_ptr->abr_capacity * AMSC_QCO_QDLF;

		reduced_cap2 = temp_pdesc_ptr->abr_capacity * 
			((AMSC_QCO_b*target_queue_length)/(((AMSC_QCO_b - 1) *current_queue_length) + target_queue_length));

		if (reduced_cap1 > reduced_cap2)
			temp_pdesc_ptr->abr_capacity = reduced_cap1;
		else
			temp_pdesc_ptr->abr_capacity = reduced_cap2;

		/* Print some debugging information			*/
		if (LTRACE_QCO_ACTIVE)
			{
			sprintf (disp_string, "Final ABR capacity: %f", temp_pdesc_ptr->abr_capacity);
			op_prg_odb_print_minor (disp_string, OPC_NIL);
			}
		}

	FOUT;
	}

static int
ams_atm_sw_compute_abr_queue_length (AtmT_Port_Desc* temp_pdesc_ptr)
	{
	int			queue_length = 0;
	int			num_queues, num_pools, q_index, p_index;
	
	OmsT_Qm_Queue_Pool        *pool_ptr = OPC_NIL;
	OmsT_Qm_Queue_Pool        *mother_pool_ptr = OPC_NIL;
	AtmT_Queue_Configuration  *queue_config_ptr = OPC_NIL;

	
	/** This function computes the queue length of	**/
	/** all ABR queues in the given port.			**/
	FIN (ams_atm_sw_compute_queue_length (<args>));
	
	/* Cache the mother pool pointer                            */
	mother_pool_ptr = temp_pdesc_ptr->qm_info->child_queue_pool_ptr;
	
	/* Determine if per VC queues are used or not               */
	if (temp_pdesc_ptr->per_vc_queues_used)
		{
		/* Determine the number of subpools                     */	
		num_pools = mother_pool_ptr->attributes_ptr->no_queues;
		}
	else
		{
		/* The number of pools is one - mother pool             */
		num_pools = 1;
		
		/* Get the total number of queues for this port         */
		num_queues = mother_pool_ptr->attributes_ptr->no_queues;
		
		/* Set the pool ptr to be same as that for mother pool  */
		pool_ptr = mother_pool_ptr;
		}
	
	/* Loop through all the buffers and sum up the length of    */
	/* all the ABR buffers					                    */
	for (p_index = 0; p_index < num_pools; p_index++)
		{
		/* Get the number of queues for this subpool            */
		if (num_pools > 1)
			{
			/* There are subpools, get the subpool pointer      */
			pool_ptr = mother_pool_ptr->queue_pool_parray[p_index];
				
			/* Get the number of queues for this subpool        */
			num_queues = pool_ptr->attributes_ptr->no_queues;
			}
			
		/* For each and every ABR buffer, sum up the length     */
		for (q_index = 0; q_index < num_queues; q_index++)
			{
			/* Cache the queue configuration pointer            */
			if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
				{
				/* This is a per VC sub pool                    */ 
				queue_config_ptr = (AtmT_Queue_Configuration*)
					pool_ptr->attributes_ptr->queue_configuration[0];
				}
			else
				{
				/* This is not a per VC sub pool                */ 
				queue_config_ptr = (AtmT_Queue_Configuration*)
					pool_ptr->attributes_ptr->queue_configuration[q_index];
				}
			
			if (queue_config_ptr->the_class == AMSC_QOS_CLASS_ABR)
				queue_length += (int) oms_buffer_num_packets_get (
					pool_ptr->queue_info_parray[q_index]->buffer_handle);
			}
		}

	FRET (queue_length);
	}

static Boolean
ams_atm_sw_verify_cell_dest (Packet *atm_cell_pkptr)
	{
	Boolean					cell_destination;
	
	/** This function verifies whether a packet was **/
	/** destined for this node						**/
	FIN (ams_atm_sw_verify_cell_dest ());

	/* Initialize cell_source flag					*/
	cell_destination = OPC_FALSE;

	/* The VC forward flag is normally set to FALSE	*/
	/* in the source and destination of the call	*/
	/* and is set to true for intermediate nodes	*/
	/* At times, a node may be a source for some	*/
	/* cells and a switch for others. In this case	*/
	/* the creator object ID of the cell is checked	*/
	/* against the object ID of this node			*/
	if ((vc_ptr->forward_flag == OPC_FALSE) && (!ams_atm_sw_verify_cell_source (atm_cell_pkptr)))
		{
		/* This is the cell destination				*/
		cell_destination = OPC_TRUE;
		}

	FRET (cell_destination);
	}

static Boolean
ams_atm_sw_verify_cell_source (Packet* atm_cell_pkptr)
	{
	Boolean					cell_source;
	Objid					creator_objid;

	/** This function verifies whether a packet was	**/
	/** created at this node						**/
	FIN (ams_atm_sw_verify_cell_source ());

	/* Initialize cell_source flag				*/
	cell_source = OPC_FALSE;

	/* Obtain the creation module object ID		*/
	creator_objid = op_pk_creation_mod_get (atm_cell_pkptr);

	/* Compare the creator with this node		*/
	if (op_topo_parent (op_id_self ()) == op_topo_parent (creator_objid))
		{
		/* This is the cell source				*/
		cell_source = OPC_TRUE;
		}

	FRET (cell_source);
	}

#if 0
static void
ams_atm_sw_cell_buffer_find (void)
	{
	char				qos_class_string [256];
	char	            disp_string [512];
	
	/** This function locates a cell buffer for the	**/
	/** input cell based on its QoS requirements	**/
	FIN (ams_atm_sw_cell_buffer_find (void));	

	/* Search through the existing cell buffers		*/
	/* and locate one that matches the requested	*/
	/* traffic and QoS parameters					*/
	queue_info_ptr = vc_ptr->qinfo_ptr;

	/* If the queue info ptr is null, a correct	    */
	/* buffer could not be located					*/
	if (queue_info_ptr == OPC_NIL)
		{
		/* Print some debugging information			*/
		if ((LTRACE_ACTIVE) && (call_dsptr != OPC_NIL))
			{
			ams_qos_class_index_to_string_convert (call_dsptr->qos_desc.the_class, qos_class_string);
			sprintf (disp_string, "Unable to locate buffer for QoS Class (%s)", qos_class_string);
			op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
			}
		}
	else
		{
		/* Print some debugging information			*/
		if ((LTRACE_ACTIVE) && (call_dsptr != OPC_NIL))
			{
			ams_qos_class_index_to_string_convert (call_dsptr->qos_desc.the_class, qos_class_string);
			sprintf (disp_string, "Selected Q%d for QoS Class (%s)", 
				queue_info_ptr->queue_index, qos_class_string);
			op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
			}
		}
		
	FOUT;
	}
#endif

static Boolean
ams_atm_sw_epd_ppd_check (void)
	{
	char    					msg_str[120];  	
	OmsT_Qm_Queue_Pool     		*pool_ptr = OPC_NIL;
	AtmT_Queue_Configuration 	*queue_config_ptr = OPC_NIL;
	int 						cur_bufsize = 0;
	
	/** This functions uses EPD/PPD thresholds specified 	**/
	/** to determine if a cell can be enqueue or not.		**/
	FIN (ams_atm_sw_epd_ppd_check (void));

	/* Cache the pool pointer for this port  		 */
	pool_ptr = queue_info_ptr->parent_queue_pool_ptr;
		
	if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
		queue_config_ptr = (AtmT_Queue_Configuration*) 
			pool_ptr->attributes_ptr->queue_configuration[0];
	else
		queue_config_ptr = (AtmT_Queue_Configuration*)
			pool_ptr->attributes_ptr->queue_configuration[queue_info_ptr->queue_index];
	
	/* Get the current buffer size                   */
	cur_bufsize = (int) oms_buffer_num_packets_get (queue_info_ptr->buffer_handle);
	
	/* Check EPD/PPD thresholds before enqueuing DATA cells.	*/
    /* Assumes only one connection and one port buffer. 		*/
    if (FIRST_CELL) 
		{		
		/* Initialize EPD/PPD active flags */
		call_dsptr->EPD_activated = OPC_FALSE;
		call_dsptr->PPD_activated = OPC_FALSE;
		
		if (LTRACE_EPDPPD)
			{
			sprintf (msg_str, "Current buffer size= %d. CLP0EPD threshold= %d. CLP1EPD threshold= %d. CLP= %d" , 
				cur_bufsize, queue_config_ptr->clp0epd_thres, queue_config_ptr->clp1epd_thres, clp_value);
			op_prg_odb_print_major (msg_str, OPC_NIL);
            }
       
		/* Check if thresholds exceed EPD.	*/
        if (clp_value == AMSC_ATM_CLP_HIGH)
			{
			if (cur_bufsize > queue_config_ptr->clp0epd_thres)
				{
				/* CLP0EPD exceeded. Discard CLP=0 cell. */
				call_dsptr->EPD_activated = OPC_TRUE;			
				
				if (LTRACE_EPDPPD)
					op_prg_odb_print_major ("Buffer exceed CLP0EPD threshold. Discard CLP0 cell.", OPC_NIL);	
				
				FRET (OPC_FALSE);
				}
			}
		else if (cur_bufsize > queue_config_ptr->clp1epd_thres)
			{
			/* CLP1EPD exceeded. Discard CLP=1 cell. */     
			call_dsptr->EPD_activated = OPC_TRUE;
				
			if (LTRACE_EPDPPD)
				op_prg_odb_print_major ("Buffer exceeds CLP1EPD threshold. Discard CLP1 cell.", OPC_NIL);
			
			FRET (OPC_FALSE);
			}	
		
		if (LTRACE_EPDPPD)
			op_prg_odb_print_major ("Buffer DOES NOT exceed the EPD threshold.  Enqueue the cell.", OPC_NIL);		
		/* EPD threshold not exceeded. Enqueue cell. */
		FRET (OPC_TRUE);
		}
	else if (LAST_CELL)
		{
		/* Last cell should already be discarded by atm_trans if EPD is active 	*/
		/* if (call_dsptr->EPD_activated) 	*/
		/*	  FRET (OPC_FALSE);		   		*/
				
		/* Even if PPD is activated, the last cell is transmitted to 	*/
		/* avoid confusion at the receiver. Reset PPD flag.				*/
		call_dsptr->PPD_activated = OPC_FALSE;
		if (LTRACE_EPDPPD)
			op_prg_odb_print_major ("Last cell is transmitted even if PPD is activated.", OPC_NIL);
		FRET (OPC_TRUE);		
		}
	
	else 
		{
		if (LTRACE_EPDPPD)
			{
			sprintf (msg_str, "Current buffer size= %d. CLP0PPD threshold= %d. CLP1PPD threshold= %d. CLP= %d" , 
				cur_bufsize, queue_config_ptr->clp0ppd_thres, queue_config_ptr->clp1ppd_thres, clp_value);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		
		/* Check if thresholds exceed PPD.	*/
		if (clp_value == AMSC_ATM_CLP_HIGH) 
			{
			if (cur_bufsize > queue_config_ptr->clp0ppd_thres)
				{
				/* CLP0PPD exceeded. Discard CLP=0 cell. */ 
				call_dsptr->PPD_activated = OPC_TRUE;
				
				if (LTRACE_EPDPPD)
					op_prg_odb_print_major ("Buffer exceeds CLP0PPD threshold. Discard CLP0 cell.", OPC_NIL);
			
				FRET (OPC_FALSE);
				}
			}
		else if (cur_bufsize > queue_config_ptr->clp1ppd_thres)
				{
				/* CLP1PPD exceeded. Discard CLP=1 cell. */
				call_dsptr->PPD_activated = OPC_TRUE;
				
				if (LTRACE_EPDPPD)
					op_prg_odb_print_major ("Buffer exceeds CLP1PPD threshold. Discard CLP1 cell.", OPC_NIL);
			
				FRET (OPC_FALSE);
				}
		
		if (LTRACE_EPDPPD)
			op_prg_odb_print_major ("Buffer DOES NOT exceed the PPD threshold.  Enqueue the cell.", OPC_NIL);

		/* PPD threshold not exceeded.  Enqueue cell. */
		FRET (OPC_TRUE);
		}
	}

			
static void
ams_atm_sw_transmit_cell (OmsT_Qm_Queue_Info* qinfo_ptr, Packet* atm_cell_pkptr, 
	int output_port, double deq_delay, Boolean is_new_rm_cell)
	{
	int			stream_index;
	Ici*		qos_ici_ptr = OPC_NIL;

	/** This function transmits a cell on an output port	**/
	FIN (ams_atm_sw_transmit_cell (<args>));
	
	if (atm_cell_pkptr == OPC_NIL)
		ams_atmsw_error ("Unable to extract cell from buffer", OPC_NIL, OPC_NIL);
	
	/* Get the ici from the packet and destroy it */
	qos_ici_ptr = op_pk_ici_get (atm_cell_pkptr);
	if (qos_ici_ptr != OPC_NIL)
		op_ici_destroy (qos_ici_ptr);
	
	/* Perform following operation if this cell	*/
	/* is not a new RM cell created now.		*/
	if (!is_new_rm_cell)
		{
		/* Obtain cell information					*/
		ams_atm_sw_obtain_cell_information (atm_cell_pkptr);

		/* If this is an RM cell and ERICA is ON,	*/
		/* compute the ER value and place in cell	*/
		/* If this is a data cell and EFCI is on,	*/
		/* set the EFCI indicator based on the		*/
		/* queue thresholds							*/
		if (rm_cell_flag)
			{
			/* If this is a BRM cell and ERICA is	*/
			/* ON, compute ER and place in cell		*/
			if (ERICA && (direc == AMSC_DIR_REVERSE))
				{
				ams_atm_sw_compute_er (atm_cell_pkptr);
				}
			}
		else
			{
			/* If EFCI is ON, set the EFCI value	*/
			/* based on the queue thresholds		*/
			if (EFCI && !SIG_CELL)
				{
				ams_tm_set_efci_indicator (atm_cell_pkptr, qinfo_ptr);
				}
			}
		}
	
	/* Obtain the stream index to the transmitter.	*/
	stream_index = atm_state_ptr->port_data.port_array [output_port].sw_out_stream_index [0];
	
	/* If the call has already been released	*/
	/* destroy the packet that is to be sent	*/
	if ((input_vc_ptr != OPC_NIL) && (input_vc_ptr->call_desc_ptr == OPC_NIL))
		{
		op_pk_destroy (atm_cell_pkptr);
		
		FOUT;
		}
   
	/* If it is a hard connection, do not check as	*/
	/* the call reference is different on each port	*/
	if ((!SIG_CELL) && ((input_vc_ptr == OPC_NIL) || 
		((input_vc_ptr->call_desc_ptr->conn_type != AtmC_Conn_Type_PVC) &&
		(input_vc_ptr->call_desc_ptr->conn_type != AtmC_Conn_Type_PVP))))
		{
		/* If the cell is not a signaling cell check if the	*/ 
		/* call has already been released.					*/
		if ((call_dsptr == OPC_NIL) ||
			(vc_ptr->call_desc_ptr->status != AMSC_ATM_CALL_STATUS_ACTIVE) ||
			(vc_ptr->call_desc_ptr->call_ref != call_ref_in_pkt))
			{
			/* Either the call has not yet been setup	*/
			/* or it has been released already or a new */
			/* call has been setup with same VPI and 	*/
			/* VCI values.						 		*/
			op_pk_destroy (atm_cell_pkptr);
			
			FOUT;
			}
		}
	
	if (!sim_efficiency)
		{
		/* Obtain the stream index to the transmitter.	*/
		if (!(atm_state_ptr->port_data.port_array [output_port].logical_port))
			{
			/* Regular physical port. */
			stream_index = atm_state_ptr->port_data.port_array [output_port].sw_out_stream_index [0];
			
			/* Send the cell to the transmitter	*/
			op_pk_send_delayed (atm_cell_pkptr, stream_index, deq_delay);
			}
		else
			{
			/* Logical port. */
			if (op_pk_encap_flag_is_set (atm_cell_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
				{
				/* This is a bgutil cell - it requires a special sending procedure */
				ams_atm_sw_transmit_bgutil_cell (atm_cell_pkptr, output_port, deq_delay); 
				}
			else 
				{
				stream_index = ams_atm_ima_outstrm_get (&atm_state_ptr->port_data.port_array [output_port], OPC_NIL);
				
				/* Send the cell to the transmitter	*/
				op_pk_send_delayed (atm_cell_pkptr, stream_index, deq_delay);
				}
			}
		}
	else
		{		
		/* Transmit the cell in the efficient mode	*/
		ams_atm_sw_transmit_cell_efficient (atm_cell_pkptr, deq_delay);
		}

	FOUT;
	}

static void
ams_atm_sw_transmit_bgutil_cell (Packet* bgutil_cell_pkptr, int output_port, 
	 double deq_delay)
	{
	int				stream_index; 
	AtmT_Ima_Data* 	ima_desc_ptr;
	Packet*			cell_pkptr;
	Packet*     	bgutil_pkptr; 
	int 			num_active_phy_ports; 
	int 			ith_phy_port; 
	double 			ratio; 
	OmsT_Bgutil_Tracer_Packet_Info* trc_pkt_info_ptr = OPC_NIL; 
	int				tx_index; 
	Packet* 		atm_payload_pkptr = OPC_NIL; 
	Packet* 		cpcs_pdu_ptr = OPC_NIL; 
	static Sbhandle reassembly_buffer; 
	static Sbhandle segm_buffer; 
	static Boolean 	buffers_created = OPC_FALSE; 	
	
	/* This function is used to transmit a bgutil cell across   */
	/* an IMA link taking care to split the bgutil flow across  */
	/* the physical ports bundled up in the IMA link. 			*/
	FIN (ams_atm_sw_transmit_bgutil_cell (bgutil_cell_pkptr, deq_delay)); 
	
	ima_desc_ptr = atm_state_ptr->port_data.port_array [output_port].ima_desc_ptr; 
	
	/* Find out how many physical ports in IMA bundle are active */
	num_active_phy_ports = ams_atm_ima_num_active_ports_get (ima_desc_ptr); 
	
	/* Prepare to divide flow rates carried  */
	/* by tracer equally among active ports. */
	ratio = (double) 1.0 / num_active_phy_ports; 
	
	for (ith_phy_port = 0; ith_phy_port < num_active_phy_ports; ith_phy_port++ )
		{
		/* Cache a copy of the packet for sending */
		/* The tracer information inside this copy */
		/* is not duplicated yet. */
		cell_pkptr = op_pk_copy (bgutil_cell_pkptr); 
		
		/* Note that the op_pk_copy does not make */
		/* a copy of the packet that entered the  */
		/* SAR buffer and was extracted as this   */
		/* atm cell. It only makes a copy of the  */
		/* ATM cell without touching its pre-SAR  */
		/* packet within. Since the bgutil packet */
		/* is encapsulated within the pre-SAR pkt,*/
		/* then the copy ATM cell has the same    */
		/* bgutil packet inside its unchanged pre-*/
		/* SAR packet. This is not what we need.  */
		/* We need the bgutil packet within the   */
		/* copy ATM cell to be duplicated at this */
		/* point. Hence we need to extract the pre*/
		/* SAR packet from the copy ATM cell, as  */
		/* a way to ensure the pre-SAR packet is  */
		/* duplicated along with the bgutil pkt.  */
		
		/* Get a copy of the payload */
		op_pk_nfd_get (cell_pkptr, "payload", &atm_payload_pkptr); 
		
		/* In order to extract the pre-SAR packet that went     */
		/* into this ATM cell, we need to artificially insert   */
		/* the packet into a re-assembly buffer from which we   */
		/* will subsequently extract the pre-SAR packet. At     */
		/* the end of this operation, we need to pass the pre-  */
		/* SAR packet through a segmentation buffer, in order   */
		/* to recover the ATM cell. This sequence of operations */
		/* starts with an ATM cell and ends with an equivalent  */
		/* ATM cell, so the entire process is transparent to    */
		/* the context outside this function. 					*/
		
		/* Make sure the necessary buffers have been created */
		if (buffers_created == OPC_FALSE)
			{
			segm_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_SEG_PAD); 
			reassembly_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);
			buffers_created = OPC_TRUE; 
			}
		
		/* Insert the ATM payload into the re-assembly buffer */ 
		op_sar_rsmbuf_seg_insert (reassembly_buffer, atm_payload_pkptr); 
		
		/* Expect it to be re-assembled instantenously */
		/* - we assume a bgutil tracer packet will not */
		/* be segmented across more than one ATM cell. */
		if (op_sar_rsmbuf_pk_count (reassembly_buffer) > 0)
			{
			cpcs_pdu_ptr = op_sar_rsmbuf_pk_remove (reassembly_buffer); 
			}
		
		if (cpcs_pdu_ptr != OPC_NIL)
			{
			/* An AAL packet have been retrieved successfully     */
			/* Obtain the tracer packet from inside this AAL. 	  */
			op_pk_encap_pk_access (cpcs_pdu_ptr, "bgutil_tracer", &bgutil_pkptr); 
			}
		
		/* Now that the bgutil_tracer has been obtained,  */
		/* throw the AAL pdu through another segmentation */
		/* so we can recover the atm payload. 			  */
		op_sar_segbuf_pk_insert (segm_buffer, cpcs_pdu_ptr, 0); 
		
		/* Expect it to be segmented instantenously */
		atm_payload_pkptr = op_sar_srcbuf_seg_remove (segm_buffer, AMSC_ATM_CELL_DATA_SIZE); 
		
		/* Set the atm payload - afterwards, there will be no */
		/* trace left of our intervention inside the copy ATM */
		/* cell. That is good: we want to make this operation */
		/* transparent to the outside. 						  */
		op_pk_nfd_set (cell_pkptr, "payload", atm_payload_pkptr); 
		
		/* If this is a destination-to-source tracer packet, its   */
		/* encapsulated bgutil_pkptr will be NIL. Check if this is */
		/* the case. */
		if (bgutil_pkptr != OPC_NIL)
			{
			/* Access the bits/sec and pkts/sec information from the    */
			/* bgutil packet. We will split this information by divding */
			/* it by the number of active physical ports.               */
			op_pk_nfd_access (bgutil_pkptr, "trac_pkt_info_ptr", &trc_pkt_info_ptr); 
		
			/* Split the ratio.									*/
			oms_bgutil_tracer_ratio_split (trc_pkt_info_ptr, ratio);

			/* Finally send the bgutil cell to the transmitter.	*/
			stream_index = ams_atm_ima_outstrm_get (&atm_state_ptr->port_data.port_array [output_port], &tx_index);
			
			/* Swap the in-flow id for the out-flow id inside the tracer */ 
			ams_atm_ima_flow_id_swap (trc_pkt_info_ptr, ima_desc_ptr, tx_index); 
			}
		else
			{
			stream_index = ams_atm_ima_outstrm_get (&atm_state_ptr->port_data.port_array [output_port], OPC_NIL);
			}
		
		/* Finally send the bgutil cell to the transmitter */
		op_pk_send_delayed (cell_pkptr, stream_index, deq_delay);
		}
	
	/* Destroy the original bgutil cell - by now,   */
	/* bgutil cells carrying a fraction of the      */
	/* original rate have been sent on all physical */
	/* ports. 										*/
	op_pk_destroy (bgutil_cell_pkptr); 
	
	FOUT; 
	}

static void
ams_atm_sw_transmit_cell_efficient (Packet* atm_cell_pkptr, double extra_delay)
	{
	Objid 		dest_trans_id;
	int			dest_trans_stream;
	double		prop_delay;
	
	/** This function uses an efficient mechanism to transmit	**/
	/** ATM cells.The cell is delivered directly				**/
	/** to the destination module. This avoids events within the**/
	/** pipeline stage. However, link statistics will not be	**/
	/** obtained as a result of using this feature				**/
	FIN (ams_atm_sw_transmit_cell_efficient (Packet*, double));

	/* Cache the Efficiency Related Parameters from the Port Description. */
	/* The Port Description for this particular port was cached after	  */
	/* the cell from its buffer in the ams_atm_sw_extract_cell function   */

    /* Obtain the Destination ATM Translation Module ID */
	dest_trans_id = pdesc_ptr->eff_trans_info.dest_trans_id;

    /* Obtain the Stream index of the stream leading to ATM Trans Module */
	dest_trans_stream = pdesc_ptr->eff_trans_info.dest_trans_stream;

	/* Obtain the Propogation Delay of the Link between this node and destination node */
	prop_delay  = pdesc_ptr->eff_trans_info.prop_delay;

	/* Efficiently Deliver the Cell to the destination. The accountable delays are	*/
	/*		1. Cell transmission delay at the transmitter 							*/
	/*		2. Link Propogation Delay												*/
	/*		3. Extra cell latency if necessary as in ATM Cloud						*/
	op_pk_deliver_delayed (atm_cell_pkptr, dest_trans_id, dest_trans_stream, 
			(pdesc_ptr->cell_tx_delay + prop_delay + extra_delay)); 

	FOUT;
	}


static void
ams_atm_sw_apply_abr_source_rules_for_all_vc (AtmT_Port_Desc*  temp_pdesc_ptr, int port_num)
	{
   	int 			i;	
	int				vp_count;

	AtmT_VP_Desc	* temp_vp_ptr;
	
	/** If no cells could be located within buffers and	**/
	/** there was no per VC queue that had a turnaround	**/
	/** set for the VC, check all the VC's within this	**/
	/** port for the turnaround flag. In the beginning	**/
	/** of simulation, it is possible that a per VC		**/
	/** buffer has not yet been created. However, a		**/
	/** turnaround flag may be true is VSVD is ON		**/
	FIN (ams_atm_sw_apply_abr_source_rules_for_all_vc (AtmT_Port_Desc*  temp_pdesc_ptr, int port));
	
	/* Reset the flag									 */
	apply_ABR_rules = OPC_FALSE;

	vp_count = temp_pdesc_ptr->vp_data.vp_count;
	temp_vp_ptr = temp_pdesc_ptr->vp_data.vp_array;
	
	for (i = 0; i < vp_count; i++, temp_vp_ptr++)
		{
		int				j;
		int				vc_count = temp_vp_ptr->vc_count;
		AtmT_VC_Desc	** vc_pptr = temp_vp_ptr->vc_array;
		
		/* Within this VP, loop through all the VC's	*/
		for (j = 0; j < vc_count; j ++, vc_pptr++)
			{
			/* If this is an ABR VC with ABR parameters	*/
			/* already initialized, check for the ABR	*/
			/* source rule requirements					*/
			if ((**vc_pptr).abr_parms)
				{
				AtmT_VC_Desc * temp_vc_ptr = *vc_pptr;
				
				/* If there is a turnaround indication	*/
				/* and it is time to send, execute ABR	*/
				/* source rules							*/
				if ((temp_vc_ptr->abr_parms->turn_around) && 
					((temp_vc_ptr->abr_parms->time_to_send - curr_sim_time) <= 0.0000001))
					{
					/* Assign the necessary state values*/
					vc_ptr 			= temp_vc_ptr;
					vp_ptr 			= temp_vp_ptr;
					vpi_value 		= i;
					vci_value 		= j;
					port_value 		= port_num;
					pdesc_ptr 		= temp_pdesc_ptr;
					call_dsptr		= temp_vc_ptr->call_desc_ptr;
					queue_info_ptr  = temp_vc_ptr->qinfo_ptr;

					/* Apply the ABR source rules		*/
					ams_atm_sw_apply_abr_source_rules ();
					}
				} /* end of if -- has abr_parms */
			} /* end of for -- all VCs for that VP */
		} /* end of for -- all VPs in that port */	
	
	FOUT;
	}

	
static Boolean
ams_atm_sw_apply_abr_source_rules (void)
	{
	double		pcr, mcr, deq_delay, svc_compl_time;
	double		pkt_deq_t, svc_time;
	Packet*		atm_cell_pkptr = OPC_NIL;
	Packet*		rm_cell_ptr = OPC_NIL;
	double		time;
	Boolean		cell_found = OPC_FALSE;
	Boolean		data_cell = OPC_FALSE;
	char		node_name[256];
	char		disp_string [512];
	double		extra_time_for_next_cell_send = 0.0;
	double		svc_compl_delay = 0.0;
	
	/** This function implements the ABR source rules. The **/
	/** source rules are documented in the ATM forum 	   **/
	/* traffic management specification version 4.0		   **/
	FIN (ams_atm_sw_apply_abr_source_rules ());

	/* Ensure that the call description pointer is valid. 	*/
	/* It may be possible under some conditions	that the 	*/
	/* call may have released for this connection but stray */
	/* cells still arrive									*/
	if (vc_ptr->call_desc_ptr == OPC_NIL)
		{
		/* Do not apply any ABR rules, exit normally		*/
		FRET (OPC_TRUE);
		}

	/* Initialize the cell found status flag				*/
	cell_found = OPC_FALSE;

	/* Check whether there is a cell existing, waiting	to 	*/
	/* be transmitted										*/
	if ((queue_info_ptr != OPC_NIL) && 
		((int) oms_buffer_num_packets_get (queue_info_ptr->buffer_handle) > 0))
		{
		/* Assign the cell found status flag				*/
		cell_found = OPC_TRUE;
		}

	/* If there is an existing cell or the turnaround flag 	*/
	/* is set to TRUE, apply the source rules				*/
	if (cell_found || vc_ptr->abr_parms->turn_around)
		{		
		/* Cache the traffic contract values of PCR and	MCR	*/
		/* within the call									*/
		pcr = vc_ptr->call_desc_ptr->traf_contract_ptr->called_ctd.src_traf_desc.pcr;
		mcr = vc_ptr->call_desc_ptr->traf_contract_ptr->called_ctd.src_traf_desc.mcr;

		/* If the actual cell rate is below TCR, send FRM 	*/
		/* cells out of rate								*/
		if (vc_ptr->abr_parms->acr < TCR)
			{
			/* Create an RM cell for the output port		*/
			rm_cell_ptr = ams_tm_create_rm (port_value, vpi_value, vci_value, 
				vc_ptr->call_desc_ptr->call_ref, AMSC_DIR_FORWARD, 
				vc_ptr->abr_parms->acr, pcr, 0, 0, 1);

			/* The RM cell is basically one cell. For the 	*/
			/* purpose of compound cell mode, set the cell 	*/
			/* count to one									*/
			cell_count = 1;
			
			/* Set the RM cell flag							*/
			rm_cell_flag = OPC_TRUE;

			/* Specify the debug str used for tracing ABR	*/
			sprintf (debug_string, "abr_rules_port_%d", port_value);

			/* Print some debugging information				*/
			if (LTRACE_ABR_ACTIVE)
				{
				sprintf (disp_string, "Sending FRM cells out of rate on port %d", port_value);
				op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
				}

			/* Issue a notification log message indicating 	*/
			/* that the cell rate has fallen to a very		*/
			/* small value									*/
			if (!acr_log_written)
				{
				ams_atm_acr_less_than_tcr_log_write (vc_ptr->abr_parms->acr, TCR);
				acr_log_written = OPC_TRUE;
				}

			/* The next time to send is dependent on the 	*/
			/* actual cell rate. ABR controls the cell rate	*/
			/* by changing the ACR value					*/
			vc_ptr->abr_parms->time_to_send = curr_sim_time + 1/vc_ptr->abr_parms->acr;

			if (LTRACE_ACTIVE)
				{
				sprintf (disp_string, "Assigning time to send %f, ACR is %f", 
					vc_ptr->abr_parms->time_to_send, vc_ptr->abr_parms->acr);
				op_prg_odb_print_minor (pid_string, disp_string, OPC_NIL);
				}
			}
		else 
			{
			/* Check whether it is time to send an RM	*/
			/* cell. RM cells are sent if the count of	*/
			/* cells transmitted exceeds Nrm or if		*/
			/* it has been Trm seconds since the last 	*/
			/* RM transmission							*/
			if (!vc_ptr->abr_parms->turn_around &&
				((vc_ptr->abr_parms->count >= Nrm) || 
				((vc_ptr->abr_parms->count > Mrm) && 
				(curr_sim_time > (vc_ptr->abr_parms->last_RM + Trm)))))
				{
				/* Compute the difference in time since	*/
				/* the last RM was sent					*/
				time = curr_sim_time - vc_ptr->abr_parms->last_RM;

				if ((time > ADTF) && (vc_ptr->abr_parms->acr > vc_ptr->abr_parms->icr))
					vc_ptr->abr_parms->acr = vc_ptr->abr_parms->icr;
				
				if (vc_ptr->abr_parms->unack >= (TBE/Nrm))
					{
					vc_ptr->abr_parms->acr = vc_ptr->abr_parms->acr * CDF;
					if (vc_ptr->abr_parms->acr < mcr)
						vc_ptr->abr_parms->acr = mcr;
					}	
				
				/* Record the change in the ACR value	*/
				if ((call_dsptr != OPC_NIL) && (AMSC_ATM_MAX_DIMENSION_INDEX > call_dsptr->call_ref))
					{
					/* Register the dimensioned stat if not done yet and write it */
					ams_atm_sw_allwd_cell_rate_stat_register_and_write (call_dsptr->call_ref, 
						(vc_ptr->abr_parms->acr * AMSC_ATM_CELL_SIZE/1000000));
					}

				/* Store information about the call so that this can	*/
				/* be printed during the endsim interrupt. For reasons	*/
				/* of efficiency, this information is only stored once	*/
				/* and printed at the end of simulation					*/
				if ((CALL_INFO_PRINT) && (call_dsptr->acr_stat_written == OPC_FALSE))
					{
					/* Obtain the hierarchical node name				*/
					oms_tan_hname_get (op_topo_parent (my_id), node_name);      
					
					/* Set a flag within this call to indicate that the	*/
					/* call information has been stored					*/
					call_dsptr->acr_stat_written = OPC_TRUE;

					/* Store information regarding this call			*/
				    ams_atm_sw_store_call_info ();	
                	}
		
 				/* Create an FRM cell for transmission	*/
				rm_cell_ptr = ams_tm_create_rm (port_value, vpi_value, vci_value, 
					vc_ptr->call_desc_ptr->call_ref,
					AMSC_DIR_FORWARD, vc_ptr->abr_parms->acr, pcr, 0, 0, 0);
				
				/* Set the cell count to one for the	*/
				/* compound cell mode					*/
				cell_count = 1;
	
				/* Specify the debug string for tracing	*/
				sprintf (debug_string, "abr_rules_port_%d", port_value);

				/* Print some debugging information		*/
				if (LTRACE_ABR_ACTIVE)
					{
					sprintf (disp_string, 
						"Sending FRM on output port %d, Current ACR value is %f (cells/sec)", 
						port_value, vc_ptr->abr_parms->acr);
					op_prg_odb_print_minor (disp_string, OPC_NIL);
					}

				/* Reassign VBR parameters				*/
				vc_ptr->abr_parms->count 		= 0;
				vc_ptr->abr_parms->last_RM 		= curr_sim_time;
				vc_ptr->abr_parms->first_turn 	= OPC_TRUE;
				vc_ptr->abr_parms->unack ++;
				}
			else 
				{
				/* If there is a turnaround flag set or	*/
				/* if this is the first turn and there	*/
				/* is no cell awaiting transmission,	*/
				/* send a BRM cell						*/
				if ((vc_ptr->abr_parms->turn_around) && 
					(vc_ptr->abr_parms->first_turn || (!cell_found)))
					{
					/* Check for the EFCI status indication	*/
					vc_ptr->abr_parms->CI_TA = vc_ptr->abr_parms->CI_TA || vc_ptr->abr_parms->CI_VC;

					/* Create a BRM cell with the relevant	*/
					/* parameters							*/
					rm_cell_ptr = ams_tm_create_rm (port_value, vpi_value, vci_value, 
						vc_ptr->call_desc_ptr->call_ref, AMSC_DIR_REVERSE, 
						vc_ptr->abr_parms->ccr_ta, vc_ptr->abr_parms->er_ta, 
						vc_ptr->abr_parms->CI_TA, vc_ptr->abr_parms->NI_TA, 0);
					
					/* Set the cell count to one for the	*/
					/* compound cell mode attribute			*/
					cell_count = 1;
					
					/* If ERICA is ON, compute feedback 	*/
					if (ERICA)
						ams_atm_sw_compute_er (rm_cell_ptr);

					/* Reset the EFCI indicator and the 	*/
					/* turnaround and first turn flags		*/
					vc_ptr->abr_parms->CI_VC = 0;
					vc_ptr->abr_parms->turn_around = vc_ptr->abr_parms->first_turn = OPC_FALSE;
	
					/* Specify the debug string for traces	*/
					sprintf (debug_string, "abr_rules_port_%d", port_value);

					/* Print some debugging information		*/
					if (LTRACE_ABR_ACTIVE)
						{
						sprintf (disp_string, "Sending BRM on output port %d", port_value);
						op_prg_odb_print_minor (disp_string, OPC_NIL);
						}
					}
				else
					{
					/* If there is a data cell, extract and	*/
					/* transmit the cell on the output port	*/
					if (cell_found)
						{
						/* Access the packet at the head of the	buffer 	*/
						atm_cell_pkptr = (Packet *) oms_buffer_access (
							queue_info_ptr->buffer_handle, 0, OPC_NIL);
			
						/* Check queue length and set EFCI bit		*/
						if (rm_cell_flag && EFCI && !SIG_CELL)
							{
							ams_tm_set_efci_indicator (atm_cell_pkptr, queue_info_ptr);
							}
						
						/* Choosing to send out a data cell */
						data_cell = OPC_TRUE;
						}
					}
				}

			/* Increment the number of cells sent on	*/
			/* this port. This is done only for data 	*/
			/* cells and RM cells sent in rate.			*/
			vc_ptr->abr_parms->count ++;

			/* Specify the debug string for traces	*/
			sprintf (debug_string, "abr_rules_port_%d", port_value);

			/* Print some debugging information						*/
			if (LTRACE_ABR_ACTIVE)
				{
				sprintf (disp_string, "Incrementing number of cells sent to %d", 
					vc_ptr->abr_parms->count);
				}

			/* Adjust the time to send based on the ACR value		*/
			vc_ptr->abr_parms->time_to_send = curr_sim_time + 1/vc_ptr->abr_parms->acr;

			if (LTRACE_ACTIVE)
				{
				sprintf (disp_string, "Assigning time to send %f, ACR is %f", 
					vc_ptr->abr_parms->time_to_send, vc_ptr->abr_parms->acr);
				op_prg_odb_print_minor (pid_string, disp_string, OPC_NIL);
				}
			}
		
		if (data_cell == OPC_FALSE)
			{
			/* An FRM or BRM cell but not a data cell is transmitted */

			/* Compute packet dequeue time and delay before dequeue */
			pkt_deq_t = ams_qm_dequeue_time_get (pdesc_ptr->qm_info, curr_sim_time, 
				pdesc_ptr->qm_info->prev_pkt_departure_time);
			deq_delay = pkt_deq_t - curr_sim_time;

			/* Compute time to service this packet and hence completion time */
			svc_time = ams_qm_service_time_get (pdesc_ptr->qm_info, rm_cell_ptr);
			svc_compl_time = pkt_deq_t + svc_time;
					
			/* Transmit the RM cell on the output port		*/
			ams_atm_sw_transmit_cell (queue_info_ptr, rm_cell_ptr, port_value, 
				deq_delay, OPC_TRUE /*is_new_rm_cell*/);
					
			extra_time_for_next_cell_send = ams_atm_sw_next_cell_send_time_find (
				rm_cell_ptr, pdesc_ptr->qm_info, queue_info_ptr->parent_queue_pool_ptr, 
				queue_info_ptr->queue_index);				
			
			if (extra_time_for_next_cell_send != ATMC_VALUE_UNASSIGNED)
				svc_compl_delay = pdesc_ptr->qm_info->prev_pkt_dequeue_time + extra_time_for_next_cell_send;
			else
				svc_compl_delay = 0.0;
			
			/* Schedule an intrpt to wake up scheduler when it is time	*/
			/* to send the next packet after this packet service.		*/
			ams_atm_sw_cell_dequeue_schedule (svc_compl_time, port_value, svc_compl_delay);			

			pdesc_ptr->qm_info->processor_busy = OPC_TRUE;	
			pdesc_ptr->qm_info->prev_pkt_dequeue_time = pkt_deq_t;
			}
		}
	
	FRET (data_cell);
	}

#if 0
static int
ams_atm_sw_get_current_slot_number (double time)
	{
	int		slot_number;

	/** This function obtains the current cell slot number	**/
	FIN (ams_atm_sw_get_current_slot_number ());

	slot_number = time / pdesc_ptr->cell_tx_delay;

	FRET (slot_number);
	}
#endif

static void
ams_atm_sw_cell_dequeue_schedule (double svc_compl_time, int port, 
	double time_for_next_cell_send)
	{
	OmsT_Qm_Info*		qm_info;
	AtmT_Port_Desc      *temp_pdesc_ptr = OPC_NIL;
	double				next_cell_deq_time = 0.0;
	
	/* AtmT_Buffer_Data*	bufdata_ptr = OPC_NIL; */

	/** This procedure schedules an interrupt at a time which	**/
	/** signifies the end of packet service. If it is ABR, it	**/
	/** blocks the processor until it is time to send next 		**/
	/** packet to enforce rate control.							**/
	FIN (ams_atm_sw_cell_dequeue_schedule (intrpt_time, port));

	/* Obtain the buffer information for this port	*/
	temp_pdesc_ptr 	= &atm_state_ptr->port_data.port_array [port];
	qm_info			= temp_pdesc_ptr->qm_info;

	/* Store the packet end-of-service time */
	next_cell_deq_time = svc_compl_time;
	
	if ((time_for_next_cell_send != 0.0) &&
		(time_for_next_cell_send > svc_compl_time))
		{
		/* There is non-zero delay to wait after completion	*/
		/* of this packet service, before dequeuing next	*/	
		next_cell_deq_time = time_for_next_cell_send; 
		}

	/* Schedule the dequeue interrupt. */
	if (!(op_ev_valid (qm_info->dequeue_evhandle) && 
			op_ev_pending (qm_info->dequeue_evhandle)))
		{
		qm_info->dequeue_evhandle = op_intrpt_schedule_self (next_cell_deq_time, port);
		
		if (qm_info->prev_pkt_departure_time < 0.0)
			qm_info->prev_pkt_departure_time = 0.0;
		else
			qm_info->prev_pkt_departure_time = next_cell_deq_time;
		}
	else
		{
		/* Check if it is necessary to advance an existing	*/
		/* interrupt which signifies next_cell_dequeue_time	*/
		if ((next_cell_deq_time > qm_info->prev_pkt_dequeue_time) &&
			(op_ev_time (qm_info->dequeue_evhandle) - next_cell_deq_time > 
				temp_pdesc_ptr->cell_tx_delay))
			{
			/* Cancel the existing timer and reschedule it	*/
			/* for the dequeue time							*/
			op_ev_cancel (qm_info->dequeue_evhandle);

			/* Reschedule the timer	*/
			qm_info->dequeue_evhandle = op_intrpt_schedule_self (next_cell_deq_time, port);
			
			}
		}

	FOUT;
	}

int
ams_atm_sw_compute_slot_offset (double time_to_send, double tx_time)
	{
	int			slot_offset;
	double		time_diff;

	/** This function computes the slot offset	**/
	/** given the time to send, current time	**/
	/** and transmission time. The slot credit	**/
	/** obtained due to rounding is returned	**/
	FIN (ams_atm_sw_compute_slot_offset ());

	/* Calculate the time difference between	*/
	/* current time and the time to send		*/
	if (time_to_send >= curr_sim_time)
		{
		time_diff = time_to_send - curr_sim_time;
		}
	else
		{
		slot_offset = 1;
		FRET (slot_offset);
		}

	/* Round up when computing the slot offset	*/
	slot_offset = ceil (time_diff/tx_time);

	FRET (slot_offset);
	}

double
ams_atm_sw_compute_slot_credit (int slot_offset, double time_to_send, double tx_time)
	{
	double		slot_credit;
	double		actual_time;

	/** This function computes the slot credit	**/
	/** that is obtained as a result of the		**/
	/** rounding up of the transmission time	**/
	FIN (ams_atm_sw_compute_slot_credit ());

	/* Calculate the actual transmission time	*/
	/* as a double value so that the round off	*/
	/* factor can be obtained					*/
	if (time_to_send >= curr_sim_time)
		{
		actual_time = (time_to_send - curr_sim_time) / tx_time;
		}
	else
		{
		actual_time = (curr_sim_time - time_to_send) / tx_time;
		}

	if (actual_time > slot_offset)
		{
		/* actual_time = AMSC_ATM_SCHEDULER_MAX_SLOTS * tx_time; */
		slot_credit = 0.0;
		FRET (slot_credit);
		}
		
	/* Compute the credit as the difference		*/
	/* between the rounded up slot offset and	*/
	/* the actual transmission slot value		*/
	slot_credit = (double) slot_offset - (double) actual_time;

	FRET (slot_credit);
	}


static void
ams_atm_sw_compute_er (Packet* rm_cell_ptr)
	{
	int					no_of_active_sources;	
	int					no_of_abr_cells_input;
	double				load_factor;
	double				fairshare;
	double				er, er_rm;
	double				this_vc_share;
	double				abr_capacity;
	double				abr_input_rate;
	Packet*				payload_ptr = OPC_NIL;
	int					backward_port;
	int					backward_vpi;
	int					backward_vci;
	AtmT_Port_Desc*		temp_pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*		temp_vp_ptr = OPC_NIL;
	AtmT_VC_Desc*		temp_vc_ptr = OPC_NIL;
	int					interval_id;
	AtmT_Frame_Fields*	pk_fd_ptr = OPC_NIL;
	char				disp_string [512];


	/** This function calculates the value of ER and	**/
	/** places it in the RM cell.						**/
	FIN (ams_atm_sw_compute_er (rm_cell_ptr));

	/* Ensure that the call description pointer is		*/
	/* valid. It may be possible under some conditions	*/
	/* that the call may have released for this 		*/
	/* connection but stray cells still arrive			*/
	if (call_dsptr == OPC_NIL)
		{
		/* Exit the function without setting the ER		*/
		FOUT;
		}

	/* Check the direction of the cell and assign the	*/
	/* port VPI and VCI of the input port				*/
	if (port_value == call_dsptr->to_src_port)
		{
		backward_port = call_dsptr->to_dest_port;
		backward_vpi = call_dsptr->to_dest_vpi;
		backward_vci = call_dsptr->to_dest_vci;
		}
	else
		{
		backward_port = call_dsptr->to_src_port;
		backward_vpi = call_dsptr->to_src_vpi;
		backward_vci = call_dsptr->to_src_vci;
		}

	/* If any of the port, VPI or VCI values are unset	*/
	/* this could be a source or a destination. In this	*/
	/* case, the ER value need not be calculated		*/
	if ((backward_port == AMSC_ATM_PORT_UNSET) ||
		(backward_vpi == AMSC_ATM_VPI_UNSET) ||
		(backward_vci == AMSC_ATM_VCI_UNSET))
		{
		/* Return out of this function					*/
		FOUT;
		}

	/* Obtain the input port description pointer		*/
	temp_pdesc_ptr = &atm_state_ptr->port_data.port_array[backward_port];
	if (temp_pdesc_ptr == OPC_NIL)
		{
		ams_atmsw_error ("Unable to determine input port information for ERICA",
			OPC_NIL, OPC_NIL);
		}

	/* Obtain the VP pointer and check its validity		*/
	temp_vp_ptr = &temp_pdesc_ptr->vp_data.vp_array [backward_vpi];
	if (temp_vp_ptr == OPC_NIL)
		{
		ams_atmsw_error ("Unable to determine input VP information for ERICA",
			OPC_NIL, OPC_NIL);
		}

	/* Obtain the VC pointer and check its validity		*/
	temp_vc_ptr = temp_vp_ptr->vc_array [backward_vci];
	if (temp_vc_ptr == OPC_NIL)
		{
		ams_atmsw_error ("Unable to determine input VC information for ERICA",
			OPC_NIL, OPC_NIL);
		}

	/* Obtain the payload portion of the RM cell		*/
	op_pk_nfd_get (rm_cell_ptr, "payload", &payload_ptr); 

	/* Access the fields within the RM cell				*/
	op_pk_nfd_access (payload_ptr, "fields", &pk_fd_ptr);

	/* Obtain the current averaging interval			*/
	interval_id = curr_sim_time / AMSC_AVG_INTVL;

	/* Specify the debug string for traces	*/
	sprintf (debug_string, "abr_rules_port_%d", port_value);

	/* Print some debugging information					*/
	if (LTRACE_ABR_ACTIVE)
		{
		sprintf (disp_string, "Interval ID %d (Port, VPI, VCI): (%d %d %d)",
			interval_id, backward_port, backward_vpi, backward_vci);
		op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
		}

	/* If this is the same as the current interval and	*/
	/* ER has already been calculated, use the existing	*/
	/* ER value instead of recomputing ER				*/
	if (interval_id == temp_pdesc_ptr->current_interval)
		{
		if (temp_vc_ptr->abr_parms->er_calculated)
			{
			/* Use the existing ER value				*/
			/* op_pk_nfd_set (payload_ptr, "ER", temp_vc_ptr->abr_parms->er);*/
			pk_fd_ptr->ER = temp_vc_ptr->abr_parms->er;

			/* Set the payload back within the cell		*/
			op_pk_nfd_set (rm_cell_ptr, "payload", payload_ptr);
			/* Set the payload back in the packet			*/
			/* op_pk_fd_set (rm_cell_ptr, AmsI_CF_Payload_Index, 
				AmsI_CF_Payload_Type, payload_ptr, AmsI_CF_Payload_Size);	*/

			/* Specify the debug string for traces	*/
			sprintf (debug_string, "abr_rules_port_%d", port_value);

			/* Print some debugging information					*/
			if (LTRACE_ABR_ACTIVE)
				{
				sprintf (disp_string, "Using existing ER to %f on port %d , (input port %d)", 
					temp_vc_ptr->abr_parms->er, port_value, input_port);
				op_prg_odb_print_minor (disp_string, OPC_NIL);
				}

			FOUT;
            }
		}


	/* Obtain number of active sources in the last		*/
	/* averaging interval								*/
	no_of_active_sources = temp_pdesc_ptr->prev_no_active_sources;

	/* Obtain the calculated ABR capacity				*/
	abr_capacity = AMSC_TARGET_UTIL * temp_pdesc_ptr->abr_capacity;

	/* Obtain the total number of cells input on the	*/
	/* input port in the last averaging interval		*/
	no_of_abr_cells_input = temp_pdesc_ptr->prev_no_cells_input;

	/* Specify the debug string for traces	*/
	sprintf (debug_string, "abr_rules_port_%d", port_value);

	/* Print some debugging information					*/
	if (LTRACE_ABR_ACTIVE)
		{
		sprintf (disp_string, "Output (Port, VPI, VCI): (%d %d %d), Executing ERICA Calculation",\
			port_value, vpi_value, vci_value);
		op_prg_odb_print_minor (pid_string, disp_string, OPC_NIL);
		sprintf (disp_string, "Number of Active Sources: %d, Number of Cells Input %d",\
			no_of_active_sources, no_of_abr_cells_input);
		op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
		}
	
	/* Calculate ABR input rate							*/
	abr_input_rate = no_of_abr_cells_input / AMSC_AVG_INTVL;

	/* Calculate load factor							*/
	load_factor = abr_input_rate/abr_capacity;

	/* Calculate fairshare for each VC					*/
	if (no_of_active_sources == 0)
		fairshare = abr_capacity;
	else
		fairshare = abr_capacity/no_of_active_sources;

	/* Calculate this VC's share						*/
	if (load_factor == 0)
		this_vc_share = abr_capacity;
	else
		this_vc_share = temp_vc_ptr->abr_parms->ccr_frm/load_factor;

	/* Calculate ER										*/
	if (this_vc_share > fairshare)
		{
		er = this_vc_share;
		}
	else
		{
		er = fairshare;
		}

	/* Check for the overload factor					*/
	if ((load_factor > 0.0) && (load_factor <= 1.1))
		{
		/* Use the maximum of the computed ER and the	*/
		/* ER in the previous interval					*/
		if (er < temp_pdesc_ptr->prev_maxERprevious)
			er = temp_pdesc_ptr->prev_maxERprevious;
		}

	/* Use the least value of the calculated ER and		*/
	/* the ABR capacity									*/
	if (er > abr_capacity)
		er = abr_capacity;

	/* Set the current ER value	to the maximum of the	*/
	/* computed value and the previous maximum			*/
	if (er > temp_pdesc_ptr->prev_maxERcurrent)
		temp_pdesc_ptr->prev_maxERcurrent = er;

	/* Compare with fairshare							*/
	if ((temp_vc_ptr->abr_parms->ccr_frm < temp_pdesc_ptr->prev_fairshare) &&
		(er >= temp_pdesc_ptr->prev_fairshare))
		er = temp_pdesc_ptr->prev_fairshare;

	/* Obtain the ER from the RM cell					*/
	/* op_pk_nfd_get (payload_ptr, "ER", &er_rm); */
	er_rm = pk_fd_ptr->ER;

	/* Specify the debug string for traces	*/
	sprintf (debug_string, "abr_rules_port_%d", port_value);

	/* Print some debugging information					*/
	if (LTRACE_ABR_ACTIVE)
		{
		sprintf (disp_string, "This VC's Share: %f, Fairshare: %f, CCR %f", this_vc_share, fairshare, temp_vc_ptr->abr_parms->ccr_frm);
		op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
		sprintf (disp_string, "ABR Capacity: %f, ER From RM: %f, Calculated ER: %f, Input rate %f, lf %f",\
			abr_capacity, er_rm, er, abr_input_rate, load_factor);
		op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
		}

	/* Take the minimum ER value						*/
	if (er_rm < er)
		er = er_rm;

	/* Save the ER value within the VC and set a flag	*/
	/* to indicate that the ER has been calculated		*/
	temp_vc_ptr->abr_parms->er = er;
	temp_vc_ptr->abr_parms->er_calculated = OPC_TRUE;

	/* Insert the new ER in the RM cell					*/
	/* op_pk_nfd_set (payload_ptr, "ER", er); */
	pk_fd_ptr->ER = er;

	/* Set the payload back within the cell				*/
	op_pk_nfd_set (rm_cell_ptr, "payload", payload_ptr);
	/* Set the payload back in the packet			*/
	/* op_pk_fd_set (rm_cell_ptr, AmsI_CF_Payload_Index, 
		AmsI_CF_Payload_Type, payload_ptr, AmsI_CF_Payload_Size);	*/

	/* Specify the debug string for traces	*/
	sprintf (debug_string, "abr_rules_port_%d", port_value);

	/* Print some debugging information					*/
	if (LTRACE_ABR_ACTIVE)
		{
		sprintf (disp_string, "Computing ER to %f on port %d , (input port %d)", er, port_value, input_port);
		op_prg_odb_print_minor (disp_string, OPC_NIL);
		}

	FOUT;
	}

static void
ams_atm_sw_store_call_info ()
	{
	Call_Info* 	call_info_details_ptr = OPC_NIL;

	/** This function stores information about the call	**/
	/** everytime an ACR value is being written out.	**/
	/** This information can be printed using the 		**/
	/** call information print attribute during the end	**/
	/** of the simulation								**/
	FIN (ams_atm_sw_store_call_info ());
	
	/* Allocate memory to store the call information and	*/
	/* verify the validity of the return value				*/
	call_info_details_ptr = (Call_Info *) op_prg_mem_alloc (sizeof (Call_Info));
	if (call_info_details_ptr == OPC_NIL)
		{
		ams_atmsw_error ("Unable to allocate memory to store call information", OPC_NIL, OPC_NIL);
		}

	/* Obtain the destination node ID based on the call's	*/
	/* destination ATM address value. Ensure the the ID		*/
	/* is valid.											*/
	call_info_details_ptr->dest_node_objid = ams_atm_sw_obtain_node_objid (call_dsptr->dest_atm_addr);
	if (call_info_details_ptr->dest_node_objid == OPC_OBJID_INVALID)
		{
		ams_atmsw_error ("Unable to get the Call Destination Node objid", OPC_NIL, OPC_NIL);
		}

	/* Obtain the source node ID based on the call's source	*/
	/* ATM address and ensure its validity					*/
	call_info_details_ptr->src_node_objid  = ams_atm_sw_obtain_node_objid (call_dsptr->calling_party_address);
	if (call_info_details_ptr->src_node_objid == OPC_OBJID_INVALID)
		{
		ams_atmsw_error ("Unable to get the Call Source Node objid", OPC_NIL, OPC_NIL);
		}
			
	/* Save the call reference number within the structure	*/
	call_info_details_ptr->call_ref_num = call_dsptr->call_ref;

	/* Inser the call information within the list for		*/
	/* printing at a later time								*/
	op_prg_list_insert (call_info_lptr, call_info_details_ptr, OPC_LISTPOS_TAIL);

	FOUT;
    }	

static Objid
ams_atm_sw_obtain_node_objid (int atm_addr)
	{
	List				process_handle_list;
	Objid				parent_id;
	int					list_size;
	OmsT_Pr_Handle		process_record_handle;

	/** This function obtains the name of the	**/
	/** node with the specified ATM address		**/
	FIN (ams_atm_sw_obtain_node_objid ());

	/* Init a list for storing all the discovered processes	*/
	op_prg_list_init (&process_handle_list);

	/* Discover all processes registered as the lms_les process	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, &process_handle_list,
		"protocol",    OMSC_PR_STRING, "atm_layer",
		"atm_address", OMSC_PR_INT32,  atm_addr, 
		OPC_NIL);
	
	/* Obtain the number of registered elements			*/
	list_size = op_prg_list_size (&process_handle_list);
	if (list_size == 0)
		{
		/* The is no node with the specified address	*/
		FRET (OPC_OBJID_INVALID);
		}

	/* If there is more than one node with the same ATM	*/
	/* address, terminate the simulation				*/
	if (list_size > 1)
		{
		ams_atmsw_error ("More than two ATM nodes with the same ATM address discovered",
			OPC_NIL, OPC_NIL);
		}

	/* Access the process object ID 					*/
	process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&process_handle_list, OPC_LISTPOS_HEAD);
	oms_pr_attr_get (process_record_handle, "node objid", OMSC_PR_OBJID, &parent_id);

	/* Only cell in list has been removed. Nothing else to free.	*/
	FRET (parent_id);
	}


static void 
ams_atm_sw_print_call_information()
	{
	char			src_node_name [OMSC_HNAME_MAX_LEN];
	char			dest_node_name[OMSC_HNAME_MAX_LEN];
	char			rprting_node_name[OMSC_HNAME_MAX_LEN];
	Call_Info* 		print_info_details_ptr = OPC_NIL;
	int 			i;

	/** This function prints information about calls for which	**/
	/** ACR values have been written out						**/
	FIN (ams_atm_sw_print_call_information());

	if (op_prg_list_size (call_info_lptr) > 0)
		{
		oms_tan_hname_get (op_topo_parent(my_id), rprting_node_name);
		printf ("\n*****Call Information (Printed by \"%s\")*****\n", rprting_node_name);
		printf ("\n");
			
		for (i=0; i<op_prg_list_size (call_info_lptr); i++)
			{
			print_info_details_ptr = (Call_Info*) op_prg_list_access (call_info_lptr, i);
			oms_tan_hname_get (print_info_details_ptr->src_node_objid,  src_node_name);
			oms_tan_hname_get (print_info_details_ptr->dest_node_objid, dest_node_name);

			printf ("Call reference number    :%d\n",   print_info_details_ptr->call_ref_num);
			printf ("Source node name         :%s\n",   src_node_name);
			printf ("Destination node name    :%s\n",   dest_node_name);
			}
			
		printf ("****************************************************************\n");
		}

	FOUT; 
	}

static void 
ams_atm_sw_print_queue_information()
	{
	char			src_node_name [OMSC_HNAME_MAX_LEN];
	char			dest_node_name[OMSC_HNAME_MAX_LEN];
	char			rprting_node_name[OMSC_HNAME_MAX_LEN];
	Queue_Info* 	print_info_details_ptr;
	int 			i;

		/** This function prints queue Information **/
		FIN (ams_atm_sw_print_queue_information());

		if (op_prg_list_size (queue_info_lptr) > 0)
			{
			oms_tan_hname_get (op_topo_parent(my_id), rprting_node_name);
        	printf ("\n*****Queue Information (Printed by \"%s\")*****\n", rprting_node_name);	
	        printf ("\n");
			
   		    for (i=0; i<op_prg_list_size (queue_info_lptr); i++)
				{
				print_info_details_ptr = (Queue_Info*) op_prg_list_access (queue_info_lptr, i);
				oms_tan_hname_get (print_info_details_ptr->src_node_objid,  src_node_name);
				oms_tan_hname_get (print_info_details_ptr->dest_node_objid, dest_node_name);
				
				printf ("Call reference number   :%d\n",   print_info_details_ptr->call_ref_num);
				printf ("Source node name        :%s\n",   src_node_name);
				printf ("Destination node name   :%s\n",   dest_node_name);
				printf ("Port queue number  #    :%d\n",   print_info_details_ptr->queue_index);
				printf ("Output port number #    :%d\n",   print_info_details_ptr->port_number);
				printf ("\n");
				}
			
			printf ("****************************************************************\n");

			}
 
	FOUT; 
	}


static void
ams_atm_sw_store_queue_info ()
	{
	Queue_Info*	queue_info_details_ptr = OPC_NIL;

	/* If the user has requested call information and this is not a	*/
	/* signaling cell, store the call and queue information. At	*/
	/* the end of simulation, these values will be printed out so	*/
	/* that the user can identify the call and which queue it is 	*/
	/* being sent into.	For efficiency purposes, this code is only	*/
	/* executed once per call when the call information attribute 	*/
	/* QUEUE_INFO_PRINT is enabled for this node					*/	
	FIN (ams_atm_sw_store_queue_info ());
	
	if ((vc_ptr->call_desc_ptr != OPC_NIL) && 
		((vc_ptr->call_desc_ptr->src_qstat_written == OPC_FALSE) || 
		(vc_ptr->call_desc_ptr->dest_qstat_written == OPC_FALSE)))
		{
		/* If the output port is in the direction of the source	*/
		/* and if this stat has not already been written out	*/
		/* obtain all information about this call and store it	*/
		/* for printing at a later time							*/
		if ((port_value == vc_ptr->call_desc_ptr->to_src_port) && 
			(vc_ptr->call_desc_ptr->src_qstat_written == OPC_FALSE))
			{
			/* Set the stat flag to true so that this is not	*/
			/* written once again								*/
			vc_ptr->call_desc_ptr->src_qstat_written = OPC_TRUE;		
			}

		/* If the output port is in the direction of the dest	*/
		/* and if this stat has not already been written out	*/
		/* obtain all information about this call and store it	*/
		/* for printing at a later time. It is possible at		*/
		/* times that the destination port is same as the		*/
		/* source in case of a source node. Verify this and		*/
		/* ensure that this information is not printed twice	*/
		/* if this is the case.									*/
		if ((port_value == vc_ptr->call_desc_ptr->to_dest_port) &&
			(vc_ptr->call_desc_ptr->dest_qstat_written == OPC_FALSE) &&
			(vc_ptr->call_desc_ptr->to_dest_port != vc_ptr->call_desc_ptr->to_src_port))
			{
			/* Set the stat flag to true so that this is not	*/
			/* written once again								*/
			vc_ptr->call_desc_ptr->dest_qstat_written = OPC_TRUE;
			}
		}
	
	/* Allocate memory to store all the necessary information	*/
	/* and verify the validity of the return value				*/
	queue_info_details_ptr = (Queue_Info *) op_prg_mem_alloc (sizeof (Queue_Info));
	
	if (queue_info_details_ptr == OPC_NIL)
		ams_atmsw_error ("Unable to allocate memory to store queue information", 
			OPC_NIL, OPC_NIL);

	/* Save the queue index, port value and the call reference	*/
	/* number													*/
	queue_info_details_ptr->queue_index		= vc_ptr->qinfo_ptr->queue_index;
	queue_info_details_ptr->port_number 	= port_value;
	queue_info_details_ptr->call_ref_num 	= vc_ptr->call_desc_ptr->call_ref;

	/* Obtain the destination node ID based on the call's	*/
	/* destination ATM address value. Ensure the the ID		*/
	/* is valid.											*/
	queue_info_details_ptr->dest_node_objid = 
		ams_atm_sw_obtain_node_objid (vc_ptr->call_desc_ptr->dest_atm_addr);
	
	if (queue_info_details_ptr->dest_node_objid == OPC_OBJID_INVALID)
		ams_atmsw_error ("Unable to get the Call Destination Node objid", OPC_NIL, OPC_NIL);

	/* Obtain the source node ID based on the call's source	*/
	/* ATM address and ensure its validity					*/
	queue_info_details_ptr->src_node_objid  = 
		ams_atm_sw_obtain_node_objid (vc_ptr->call_desc_ptr->calling_party_address);
	
	if (queue_info_details_ptr->src_node_objid == OPC_OBJID_INVALID)
		ams_atmsw_error ("Unable to get the Call Source Node objid", OPC_NIL, OPC_NIL);

	/* Store this information within the queue information list	*/
	op_prg_list_insert (queue_info_lptr, queue_info_details_ptr, OPC_LISTPOS_TAIL);

	FOUT;
    }	

static void
ams_atm_sw_allwd_cell_rate_stat_register_and_write (int dim_index, double value)
	{
	char 	stat_name_str[128];
	
	/** This function is used to register dimensioned statistics.**/
	/** A dimensioned stat is registered when it is used for the **/
	/** first time.												 **/
	FIN (ams_atm_sw_allwd_cell_rate_stat_register_and_write (int, double));

	if (acr_stat_reg_status[dim_index] == OPC_FALSE)
		{
		/* Annotate for legibility. */
		sprintf (stat_name_str, "Call Reference (%d)", dim_index);
	
		/* Register the dimensioned stat if not done yet */
		acr_handle [dim_index] = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Allowed Cell Rate (per call)(Mbps)", 
			stat_name_str, OPC_STAT_LOCAL);
		
		/* Set the registration status to TRUE */
		acr_stat_reg_status [dim_index] = OPC_TRUE;
		}
	
	/* Write the stats				*/
	Oms_Dim_Stat_Write (acr_handle [dim_index], value);
	
	FOUT;
	}

static void
ams_atm_sw_cloud_sv_init ()
    {
	Objid		my_node_id;
    int         i, port_count;
	char		cell_latency_string [128] = "UNKNOWN";
	 
    /** Initializes the state variable used for this model. **/
    FIN (ams_atm_sw_cloud_sv_init ());
 
	/* Obtain the Object ID of the surrounding node */
	my_node_id = op_topo_parent (my_id);

	/* Check if the surrounding is an ATM Cloud */
	if (op_ima_obj_attr_exists (my_node_id, "ATM Cloud Cell Loss Ratio") == OPC_FALSE)
		{
		/* Do not initialize ATM Cloud Related Parameters */
		atm_cloud_flag = OPC_FALSE;
		}
	else
		{
		/* Set a flag to indicate that this is an ATM Cloud */
		atm_cloud_flag = OPC_TRUE;

	    /* Obtain the cell loss ratio specification. */
    	op_ima_obj_attr_get (my_node_id, "ATM Cloud Cell Loss Ratio", &cell_loss_ratio);
 
	    /* Obtain the cell latency parameters. */
    	op_ima_obj_attr_get (my_node_id, "ATM Cloud Cell Latency (secs)", &cell_latency_string);
 
		/* Load the distribution with parameters specified in the attribute */
		if (strcmp (cell_latency_string, "None") == 0)
			{
			cell_latency_dhandle = oms_dist_load ("constant", 0.0, 0.0);
			}
		else
			{
			cell_latency_dhandle = oms_dist_load_from_string (cell_latency_string);
			}

	    /* Determine the number of transmitters connected to the cloud module */
	    port_count = op_topo_assoc_count (my_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX);
    	
		/* Have an array to record the transmission end time of each port */
	    port_last_txn_end_time = (double *) op_prg_mem_alloc (port_count * sizeof (double));
 
	    /* Initialize the times at which these ports indicate the   */
	    /* times at which cell transmission ended.                  */
	    for (i = 0; i < port_count; i++)
	        {
	        port_last_txn_end_time [i] = 0.0;
	        }
		
		/* Register ATM Cloud Related Statistics */
		cloud_cell_latency_shandle	= op_stat_reg ("ATM Switch.Cell Latency (secs)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL); 
		cloud_cells_fwd_shandle  	= op_stat_reg ("ATM Switch.Traffic Sent (packets/sec)", 0, OPC_STAT_LOCAL);
		cloud_bits_fwd_shandle		= op_stat_reg ("ATM Switch.Traffic Sent (bits/sec)", 0, OPC_STAT_LOCAL);
		cloud_cells_rcvd_shandle  	= op_stat_reg ("ATM Switch.Traffic Received (packets/sec)", 0, OPC_STAT_LOCAL);
		cloud_bits_rcvd_shandle 	= op_stat_reg ("ATM Switch.Traffic Received (bits/sec)", 0, OPC_STAT_LOCAL);
		cloud_cells_dropped_shandle = op_stat_reg ("ATM Switch.Traffic Dropped (packets/sec)", 0, OPC_STAT_LOCAL);
	    }

	FOUT;
	}

static double
ams_atm_sw_cloud_latency_determine (double tx_delay, Packet* PRG_ARG_UNUSED(pkptr))
    {
    double      cell_latency = 0.0;
    double      current_time;
     
    /** This function determines the latency experienced by **/
    /** the current cell. Cell latency is based on 			**/
    /** the following algorithm:                            **/
    /**  1. check if the previous cell sent to the        	**/
    /**     transmitter is still pending/ongoing its        **/
    /**     transmission. If yes, then we delay the current **/
    /**     cell by the transmission end time of the      	**/
    /**     previous datagram.                              **/
    /**  2. If the previous cell has been transmitted,    	**/
    /**     then simply send the current cell after       	**/
    /**     including a cell latency.                     	**/
    FIN (ams_atm_sw_cloud_latency_determine (tx_delay, pkptr));
 
	/* Store the current simulation time into a local	*/
	/* variable.										*/
	current_time = op_sim_time ();
	
    /* The cell must be forwarded. Compute the delay  */
    /* that this cell should experience.              */
    cell_latency = oms_dist_outcome (cell_latency_dhandle);

    /* If cell latency is negative make it zero.      */
    if (cell_latency < 0.0)
        cell_latency = 0.0;

    /* Check whether the transmission of the        	*/
    /* previous cell is complete. If not, then the  	*/
    /* current cell would be forwarded to the       	*/
    /* transmitter after modeling the transmission      */
    /* completion time of the previous cell. This might	*/
    /* result in higher latency values than expected.   */
    /* This is performed to maintain a strict FIFO      */
    /* ordering for cells traversing through the    	*/
    /* same output port of this node.                   */
	if ((cell_latency + current_time) < port_last_txn_end_time [port_value])
        {
		/* The previous cell sent on this port has	*/
		/* not completed its latency yet. We need to	*/
		/* adjust the time for this cell' forwarding. */
		/* (set it to be the same as previous one - the	*/
		/* transmitter will take care of queuing it.)	*/
		cell_latency = port_last_txn_end_time [port_value] - current_time;

		/* There is no need to update the time at	*/
		/* which this cell successfully completes	*/
		/* transmission as the variable used to		*/
		/* track this is already set to this value.	*/
		}
    else
        {
		/* The cell latency is same as the value	*/
		/* computed above.							*/
        }
 
    /* Update this port' transmission end time to reflect   */
    /* the time at which it will become free now.           */
    port_last_txn_end_time [port_value] = current_time + cell_latency + tx_delay;
	
	/* Update Cell Latency Statistics */
	op_stat_write (cloud_cell_latency_shandle, cell_latency);

	/* Return the latency value */
    FRET (cell_latency);
    }

static void
ams_atmsw_error (const char *line1, const char *line2, const char *line3)
	{
	FIN (ams_atmsw_error(line1, line2, line3))
	
	op_sim_end ("Process model <ams_atm_sw>", line1, line2, line3);
	
	FOUT	
    }

static int*
ams_atm_sw_nbr_atm_address_find (Objid nbr_rx_objid)
	{	
	Objid			trans_mod_id 				= OPC_OBJID_NULL;
	List           proc_record_handle_list;
    int             record_list_size 			= OPC_INT_UNDEF;
    OmsT_Pr_Handle  process_record_handle 		= OPC_NIL;
	AtmT_ATM_State*	nbr_atm_state_ptr			= OPC_NIL;
	
	int				i, num_assoc;
	Objid			mod_objid;
	
	/** This function obtains reference to the ATM address of the neighbor node **/
	FIN (ams_atm_sw_nbr_atm_address_find (Objid nbr_rx_objid));
	
	/* Graph walk to the ATM_layer module from the pt-pt receiver 	*/
	
	/* First step is to determine the module id of the ATM_trans 	*/
	/* module connected to the pt-pt receiver module.				*/
	trans_mod_id = op_topo_assoc (nbr_rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_QPS, 0);
	
	/* Second, find the number of modules connected to ATM_trans 	*/
	/* module.														*/
	num_assoc = op_topo_assoc_count (trans_mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_QPS);


	/* For each of the modules connected, check if it is a ATM_layer*/
	/* module by checking process registry information.				*/
	for (i=0; i < num_assoc; i++)
		{
		/* Find the object ID of the neighbor module.				*/
		mod_objid = op_topo_assoc (trans_mod_id, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_QPS, i);

		/* Init a list to store all registered atm_layer processes*/
		op_prg_list_init (&proc_record_handle_list); 

		/* Discover all the registered ATM management processes     */
		oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
            	"protocol",     OMSC_PR_STRING, "atm_layer",
				"module objid", OMSC_PR_OBJID,   mod_objid,
				OPC_NIL);

		/* Obtain the number of registered ATM_layer processes		*/
		record_list_size = op_prg_list_size (&proc_record_handle_list);
	
		if (record_list_size == 0)
			{			
			/* The neighbor module is not ATM_layer. Hence continue	*/
			continue;
			}
		else
			{			
			/* The ATM_layer module has been identified. Get its process handle */
			process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_handle_list,
																		 OPC_LISTPOS_HEAD);
			
			/* Obtain reference to ATM_state pointer */
			oms_pr_attr_get (process_record_handle, 
						  "atm_state", 	OMSC_PR_POINTER, &nbr_atm_state_ptr);
			
			/* Only one ATM layer neighbor will be present. The record of that	*/
			/* module has been removed from the list. No other memory needs to	*/
			/* be freed.														*/	

			FRET (&nbr_atm_state_ptr->atm_address);
			}
		}
	
	FRET (OPC_NIL);
	}

#if defined (__cplusplus)
extern "C" {
#endif
static OmsT_Qm_Pkt_Info
ams_atm_sw_classifier (Packet* PRG_ARG_UNUSED (pkptr), OmsT_Qm_Queue_Pool** pool_pptr, int* enq_id_ptr)
	{
	AtmT_Pkt_Info				atm_pkt_info;
	OmsT_Qm_Pkt_Info			qm_pkt_info;
	
	/** This function returns the AtmT_Pkt_Info and also sets the queue and **/
	/** the pool in which the packet has to be enqueued                     **/
	FIN (ams_atm_sw_classifier (Packet* pkptr, OmsT_Qm_Queue_Pool** pool_pptr, int* enq_id_ptr));
	
	/* If this packet is a data cell, check if its call	*/
	/* has been released already. 						*/
	if (!SIG_CELL && call_dsptr == OPC_NIL)
		{
		/* Set the queue index of the queue */
		*enq_id_ptr = atm_pkt_info.queue_id = OMSC_UNASSIGNED;
		qm_pkt_info.atm_pkt_info = atm_pkt_info;
		*pool_pptr = OPC_NIL;
		
		FRET (qm_pkt_info);
		}
	
	/* Search through the existing cell buffers		*/
	/* and locate one that matches the requested	*/
	/* traffic and QoS parameters					*/
	queue_info_ptr = vc_ptr->qinfo_ptr;
	
	/* Set the queue index of the queue */	
	*enq_id_ptr = atm_pkt_info.queue_id = queue_info_ptr->queue_index;
	
	/* Set the pointer to the pool      */
	*(pool_pptr) = queue_info_ptr->parent_queue_pool_ptr;
	
	qm_pkt_info.atm_pkt_info = atm_pkt_info;
	
	FRET (qm_pkt_info);
	}
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

static OmsT_Buffer_Insert 
ams_atm_sw_packet_enqueue_test (OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Info* q_info_ptr, Packet* pkptr, OmsT_Qm_Pkt_Info qm_pkt_info)
	{
  	Boolean		ok_to_enqueue = OPC_FALSE;
	Boolean		debug_active = OPC_FALSE;
	double		packet_size = 0.0;
	double		total_number_of_bytes_in_pool = 0.0;

	OmsT_Qm_Queue_Pool* pool_ptr = OPC_NIL;
	AtmT_Queue_Configuration* queue_config_ptr = OPC_NIL;
	
	/** This function is a call back from the oms qm package 	**/
	/** It determines if the packet has to be enqueued in the	**/
  	/** specified queue or not. If the packet cannot be enqueued**/
	/** then this function destroys the packet 					**/	
	FIN (ams_atm_sw_packet_enqueue_test (<args>));

	debug_active = LTRACE_ACTIVE;
	
	/* Register queue specific stats once */
	if (!q_info_ptr->stats_regd)
		ams_atm_sw_queue_stats_register (q_info_ptr, port_value);
	
	/* Store the necessary (call <--> queue) info	*/
	/* to be printed at the end of simulation.		*/
	if (!SIG_CELL && QUEUE_INFO_PRINT)
		ams_atm_sw_store_queue_info ();
	
	/* Print packet information if necessary */
	if (debug_active)
		ams_qm_pktinfo_print (pkptr, qm_pkt_info);

	/* Signaling cells are enqueued in Queue (0)	*/
	/* This queue is modeled as an infinite buffer	*/
	/* and signaling cells are not subject to cell	*/
	/* loss											*/
	if (SIG_CELL)
		{
		/* Print some debugging information			*/
		if (debug_active)
			op_prg_odb_print_major (pid_string, 
				"Signaling traffic will be enqueued in Q(0)", OPC_NIL);

		/* Return a true status as the cell can	be	*/
		/* enqueued in this buffer					*/
		ok_to_enqueue = OPC_TRUE;
		}
	else
		{
		/* This is a data cell, enforce buffer size 	*/
		/* limit and drop policies if necessary.		*/
		
		/* Get the packet size in bytes.*/
		packet_size = (double) op_pk_total_size_get (pkptr) / 8.0;
		total_number_of_bytes_in_pool = oms_buffer_pool_num_bytes_get (qm_info->buffer_pool_handle);
		
		/* Check for space in the port shared memory */
		if (packet_size + total_number_of_bytes_in_pool > qm_info->max_buffer_size)
			{
			/* Print some debugging information  */
			if (debug_active)
				op_prg_odb_print_major (pid_string,
					"Not enough STORAGE CAPACITY in the output port shared memory", OPC_NIL);

			ok_to_enqueue = OPC_FALSE;
			}
		else
			{
			/* Cache the pool pointer for this port  */
			pool_ptr = q_info_ptr->parent_queue_pool_ptr;
		
			/* If shared memory test passed - performed following tests */
			if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
				{
				/* The selected queue is in a per-vc pool. 			*/			
			
				/* Check for space in the queue and also perform	*/
				/* EPD/PPD for non-background traffic flows. 		*/
				queue_config_ptr = (AtmT_Queue_Configuration*)
					pool_ptr->attributes_ptr->queue_configuration[0];
			
				if (queue_config_ptr->max_bufsize >= (cell_count +
					(int) oms_buffer_num_packets_get (q_info_ptr->buffer_handle)))
					{
					ok_to_enqueue = OPC_TRUE;
				
					if (op_pk_encap_flag_is_set (pkptr, OMSC_MICRO_SIM_PACKET_MARKER)||
						op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
						{
						/* Capture both micro-sim packets and tracer packets */
						if (!IS_NO_DROP_POLICY_FOR_BGUTIL_LOG_WRITTEN)
							{
							ams_atm_no_epd_ppd_support_for_bgutil_log_write (
								call_dsptr->qos_desc.the_class);
							
							NO_DROP_POLICY_FOR_BGUTIL_LOG_WRITE_DONE;
							}
						}
					else
						{
						/* Make use of EPD/PPD thresholds to determine	*/
						/* if a cell can be enqueued.					*/
						ok_to_enqueue = ams_atm_sw_epd_ppd_check ();
						}
					}
				else
					{
					ok_to_enqueue = OPC_FALSE;
					
					/* Print some debugging information         */
					if (debug_active)
						op_prg_odb_print_major (pid_string,
							"Not enough STORAGE CAPACITY in the output port buffer", OPC_NIL);
					}
				}
			else 
				{
				/* The selected queue is not a Per-VC pool.	*/
				/* Check for space in the queue 			*/
				queue_config_ptr = (AtmT_Queue_Configuration*)
					pool_ptr->attributes_ptr->queue_configuration[q_info_ptr->queue_index];

				if (queue_config_ptr->max_bufsize >= (cell_count +
					(int) oms_buffer_num_packets_get (q_info_ptr->buffer_handle)))
					{
					/* Print some debugging information         */
					if (debug_active)
						op_prg_odb_print_major (pid_string, "Buffer Enqueue Test Passed",
							"Adequate buffer capacity for non-signaling cell",	OPC_NIL);

					/* Return a true status as the cell can be  */
					/* enqueued within this buffer              */
					ok_to_enqueue = OPC_TRUE;
					}
				else
					{
					/* Print some debugging information         */
					if (debug_active)
						op_prg_odb_print_major (pid_string,
							"Not enough STORAGE CAPACITY in the output port buffer", OPC_NIL);

					/* There is not enough storage capacity     */
					/* and hence the cell cannot be enqueued    */
					ok_to_enqueue = OPC_FALSE;
					}
				} 	
			}	/* per-q enqueue test */		
		}	/* enqueue test for data cell */

	if (ok_to_enqueue)
		{
		FRET (OmsC_Buffer_Insert_After);
		}
	else
		{
		/* The packet needs to be destroyed		*/
		/* Relevant cell loss ratio stats are   */
		/* updated								*/
		
		/* Print some debugging information	*/
		if (debug_active)
			op_prg_odb_print_minor ("CELL is being discarded", OPC_NIL);

		/* Update cell loss ratio statistic	*/
		if (call_dsptr != OPC_NIL)
			{
			ams_atm_CLR_stats_discard_update (call_dsptr->qos_desc.the_class, 
				pkptr, call_dsptr->call_ref);
			
			/* Write a notification log once indicating that	*/
			/* there is cell loss at this switch				*/
			if (!IS_CELL_LOSS_LOG_WRITTEN)
				{
				ams_atm_sw_cell_loss_log_write (call_dsptr->qos_desc.the_class);
				
				/* Mark that the cell loss log is written	*/
				CELL_LOSS_LOG_WRITE_DONE;
				}
			}

		FRET (OmsC_Buffer_Insert_Ignore_Element);
		}
	}
	
static Boolean
ams_atm_sw_packet_dequeue_test (OmsT_Qm_Queue_Info* qinfo_ptr)
	{
	OmsT_Qm_Queue_Pool 			*pool_ptr 			= OPC_NIL;
	AtmT_Queue_Configuration	*queue_config_ptr 	= OPC_NIL;
	Packet						*atm_cell_pkptr		= OPC_NIL;
	Boolean						cell_source			= OPC_FALSE;
	Boolean						data_cell_send		= OPC_FALSE;
	Boolean						cell_destination 	= OPC_FALSE;
	AtmT_Port_Desc				*temp_pdesc_ptr 	= OPC_NIL;
	AtmT_VP_Desc				*temp_vp_ptr 		= OPC_NIL;
	AtmT_VC_Desc				*temp_vc_ptr 		= OPC_NIL;
	AtmT_Call_Desc				*temp_call_dsptr 	= OPC_NIL;
	int							q_index 			= 0;
	
	/** This function determines the type of the queue and **/
	/** if the queue is per VC ABR type and the turnaround **/
	/** flag is set, then it applies the ABR rules. 	   **/
	/** If it is not per VC ABR, then it returns a TRUE so **/
	/** that packet can be sent. If it is per VC ABR and   **/
	/** also the packet needs to be sent, it still returns **/
	/** a TRUE. If the packet does not need to be sent, it **/
	/** returns a FALSE in that case.					   **/
	FIN (ams_atm_sw_packet_dequeue_test (OmsT_Qm_Queue_Info* qinfo_ptr));
	
	/* Cache the pool pointer and the queue config ptr	   	*/			
	pool_ptr = qinfo_ptr->parent_queue_pool_ptr;
	q_index = qinfo_ptr->queue_index;
	
	if (pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
		{
		/* This is a per VC sub pool						*/
		queue_config_ptr = (AtmT_Queue_Configuration*)
			pool_ptr->attributes_ptr->queue_configuration [0];
		}
	else
		{
		/* This is a per class sub pool or mother pool		*/
		queue_config_ptr = (AtmT_Queue_Configuration*)
			pool_ptr->attributes_ptr->queue_configuration [q_index];
		}
	
	/* Check to see if this is per VC ABR queue				*/
	if ((queue_config_ptr->queue_label == AMSC_PER_VC_QUEUE) &&
		(queue_config_ptr->the_class == AMSC_QOS_CLASS_ABR))
		{
		/* This is a per VC ABR queue		  				*/
		/* Obtain the call description pointer 				*/
		temp_pdesc_ptr = &atm_state_ptr->port_data.port_array [(queue_config_ptr->vc_id_ptr [q_index])->port];
		temp_vp_ptr = &temp_pdesc_ptr->vp_data.vp_array [(queue_config_ptr->vc_id_ptr [q_index])->vpi];
		temp_vc_ptr = temp_vp_ptr->vc_array [(queue_config_ptr->vc_id_ptr [q_index])->vci];
		temp_call_dsptr = temp_vc_ptr->call_desc_ptr;
		
		/* If there are cells in the buffer, verify	from 	*/
		/* the cell if is this is acting as a source 		*/
		/* endsystem for this call							*/
		if ((int) oms_buffer_num_packets_get (qinfo_ptr->buffer_handle) > 0)
			{
			/* Access the packet at the head of the	buffer 	*/
			atm_cell_pkptr = (Packet *) oms_buffer_access (qinfo_ptr->buffer_handle, 0, OPC_NIL);
			
			if (atm_cell_pkptr == OPC_NIL)
				ams_atmsw_error ("Unable to access cell within buffer", OPC_NIL, OPC_NIL);
			
			/* Check if this is the cell source		 		*/
			cell_source = ams_atm_sw_verify_cell_source (atm_cell_pkptr);
			}
		
		/* If the VSVD mode is on i.e the VSVD mode	is set	*/
		/* to true or if this is a source endsystem and 	*/
		/* also if the turnaround flag is true, the ABR 	*/
		/* rules must be applied							*/
		if (VSVD_ON || 
			(temp_vc_ptr->abr_parms->turn_around && 
			((temp_vc_ptr->abr_parms->time_to_send - curr_sim_time) <= 0.0000001)))
			{
			/* Before the rules are applied, the state  */
			/* state variables are set to their correct	*/
			/* values									*/
			pdesc_ptr 		= temp_pdesc_ptr;
			vp_ptr 			= temp_vp_ptr;
			vc_ptr 			= temp_vc_ptr;
			call_dsptr 		= temp_call_dsptr;
			port_value 		= (queue_config_ptr->vc_id_ptr [q_index])->port;
			vpi_value 		= (queue_config_ptr->vc_id_ptr [q_index])->vpi;
			vci_value 		= (queue_config_ptr->vc_id_ptr [q_index])->vci;
			queue_info_ptr  = qinfo_ptr;
				
			/* Apply the ABR source rules */
			data_cell_send = ams_atm_sw_apply_abr_source_rules ();
				
			/* If the ABR rules have been applied and if a mgmt	*/
			/* cell (FRM/BRM) has been sent, update qscheme vars*/
			if (!data_cell_send)
				{
				/* Update qscheme specific variables on packet  */
				/* dequeue on all ancestor pools to this queue.	*/
				oms_qm_pool_branch_update (qinfo_ptr, OPC_NIL);	
				}		
							
			FRET (data_cell_send);
			}
		else
			{
			/* ABR rules are not applied. */
			FRET (OPC_TRUE);
			}
		}
	else	
		{
		/* This is not a per VC ABR queue, return TRUE	*/
		FRET (OPC_TRUE);
		}
	}

static void
ams_atm_sw_print_qscheme_info (OmsT_Qm_Queue_Pool* mother_pool_ptr)
	{
	OmsT_Qm_Queue_Pool* pool_ptr = OPC_NIL;
	OmsT_Qm_Queue_Info* qinfo_ptr = OPC_NIL;
	OmsT_Qm_WRR_Vars* wrr_ptr = OPC_NIL;
	int p_index = 0;
	int q_index = 0;
	
	/** This function prints the queue scheme parameters   **/
	/** used and their values for all the queues and sub   **/
	/** pools for a given port                             **/
	FIN (ams_atm_sw_print_qscheme_info (OmsT_Qm_Queue_Pool* mother_pool_ptr));
	
	printf ("\n\n*************************************************************\n");
	printf ("*******************Mother Pool Information*******************\n");
	printf ("*************************************************************\n");
	printf ("Queue Scheme:\t%d\n", mother_pool_ptr->queue_processing_scheme);
	/* printf ("Queue to Service:\t%d\n", mother_pool_ptr->queue_to_service); */
	if (mother_pool_ptr->queue_processing_scheme == OmsC_Qm_WRR_Queuing)
		{
		printf ("Queue Counter Sum:\t%.2f\n", mother_pool_ptr->queue_counter_sum);
		printf ("Queue Weight Sum:\t%.2f\n\n", mother_pool_ptr->queue_weight_sum);
		}
	
	if (mother_pool_ptr->queue_pool_parray != OPC_NIL)
		{
		for (p_index = 0; p_index < mother_pool_ptr->attributes_ptr->no_queues; p_index ++)
			{
			printf ("\n*********************Sub Pool Information********************\n\n");
			pool_ptr = mother_pool_ptr->queue_pool_parray [p_index];	
			printf ("Pool: %d\tQueue Scheme:\t%d\n", p_index, pool_ptr->queue_processing_scheme);
			/* printf ("\tQueue to Service:\t%d\n", pool_ptr->queue_to_service); */
			if (mother_pool_ptr->queue_processing_scheme == OmsC_Qm_WRR_Queuing)
				{
				wrr_ptr = (OmsT_Qm_WRR_Vars *) pool_ptr->qscheme_vars_ptr;
				printf ("\tQueue Counter:\t%d\t", wrr_ptr->queue_counter);
				printf ("\tQueue Weight:\t%d\n", wrr_ptr->queue_weight);
				}
			
			if (pool_ptr->queue_processing_scheme == OmsC_Qm_WRR_Queuing)
				{
				printf ("\tQueue Counter Sum:\t%.2f", pool_ptr->queue_counter_sum);
				printf ("\tQueue Weight Sum:\t%.2f\n", pool_ptr->queue_weight_sum);
				}
			for (q_index = 0; q_index < pool_ptr->attributes_ptr->no_queues; q_index ++)
				{
				printf ("\n********************Queue Information**********************\n\n");
				qinfo_ptr = pool_ptr->queue_info_parray [q_index];
				printf ("\tQueue: %d\n", q_index);
				if (pool_ptr->queue_processing_scheme == OmsC_Qm_WRR_Queuing)
					{
					wrr_ptr = (OmsT_Qm_WRR_Vars *) qinfo_ptr->qscheme_vars_ptr;
					printf ("\t\tQueue Counter:\t%d\t", wrr_ptr->queue_counter);
					printf ("Queue Weight:\t%d\n", wrr_ptr->queue_weight);
					}
				} /* end of for -- num of queues */
			} /* end of for -- num of sub pools */
		} /* end of if -- if there are sub pools */
	else
		{
		for (q_index = 0; q_index < mother_pool_ptr->attributes_ptr->no_queues; q_index ++)
			{
			printf ("\n********************Queue Information**********************\n\n");
			qinfo_ptr = mother_pool_ptr->queue_info_parray [q_index];
			printf ("\tQueue: %d\n", q_index);
			if (mother_pool_ptr->queue_processing_scheme == OmsC_Qm_WRR_Queuing)
				{
				wrr_ptr = (OmsT_Qm_WRR_Vars *) qinfo_ptr->qscheme_vars_ptr;
				printf ("\t\tQueue Counter:\t%d\t", wrr_ptr->queue_counter);
				printf ("Queue Weight:\t%d\n", wrr_ptr->queue_weight);
				}
			} /* end of for -- num of queues */
		} /* end of else -- there are no sub pools */	
	
	printf ("\n*************************************************************\n");
	printf ("*************************************************************\n");
	
	FOUT;
	}

static void
ams_atm_sw_get_stat_annotation_string (OmsT_Qm_Queue_Info* qinfo_ptr, int port_num, char *str)
	{
	int			q_index, q_class_int;
	char		q_class [16];
	char		stat_annotation_str [1024];
	char		queue_str [64];
	char		pool_str [64];
	char*	  	port_name = OPC_NIL;
	
	OmsT_Qm_Queue_Pool* pool_ptr = OPC_NIL;
	AtmT_Queue_Configuration* queue_config_ptr = OPC_NIL;
	
	/** This function returns an annotation string for per queue **/
	/** stats.													 **/
	FIN (ams_atm_sw_get_stat_annotation_string (OmsT_Qm_Queue_Info* qinfo_ptr, int port_num, char *str));
	
	/* Cache the pool pointer						*/
	pool_ptr = qinfo_ptr->parent_queue_pool_ptr;
	
	/* Determine the queue index					*/
	q_index = qinfo_ptr->queue_index;
		
	/* Determine the the class of the queue			*/
	if (pool_ptr->attributes_ptr->pool_type != AtmT_Per_VC_Pool)
		{
		queue_config_ptr = (AtmT_Queue_Configuration *) pool_ptr->attributes_ptr->queue_configuration [q_index];
		if (queue_config_ptr->queue_label == AMSC_SIGNALLING_QUEUE)
			{
			/* For signaling queue, there is no class */
			q_class_int = -1;
			}
		else
			{
			/* For per class buffers */
			q_class_int = queue_config_ptr->the_class;
			}
		}
	/* For per VC buffers */
	else 
		{
		queue_config_ptr = (AtmT_Queue_Configuration *) pool_ptr->attributes_ptr->queue_configuration [0];
		q_class_int = queue_config_ptr->the_class;
		}
	
	/* Get the str from the int value of the class	*/
	switch (q_class_int)
		{
		
		case AMSC_QOS_CLASS_CBR:
				sprintf (q_class, "CBR");
				break;
		
		case AMSC_QOS_CLASS_UBR:
				sprintf (q_class, "UBR");
				break;
		
		case AMSC_QOS_CLASS_ABR:
				sprintf (q_class, "ABR");
				break;
		
		case AMSC_QOS_CLASS_RT_VBR:
				sprintf (q_class, "RT_VBR");
				break;
		
		case AMSC_QOS_CLASS_NRT_VBR:
				sprintf (q_class, "NRT_VBR");
				break;
		default:
			    q_class [0] = '\0';
				break;
		}
		
	/* Get the pool and queue names	*/
	if (pool_ptr->attributes_ptr->pool_type != AtmT_Per_VC_Pool)
		{
		sprintf (pool_str, "Per Class Buffer");
		
		if (q_class_int == -1)
			sprintf (queue_str, "Signaling Queue");
		else
			sprintf (queue_str, "%s Queue", q_class);
		}
	else
		{
		sprintf (pool_str, "Per VC %s Buffer", q_class);
		sprintf (queue_str, "Queue [%d]", q_index);
		}
		
	
	/* Find the port name from the internal port # 	*/
	port_name = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, port_num);
	
	sprintf (stat_annotation_str, "Port [%s] : %s : %s", port_name, pool_str, queue_str);
	
	strcpy (str, stat_annotation_str);
	
	FOUT;
	}

static void
ams_atm_sw_queue_stats_register (OmsT_Qm_Queue_Info *qinfo_ptr, int port_num)
	{
	char					stat_annotation_str [1024];
	OmsT_Dim_Stat_Handle	stat_handle;
	char					queue_scheme [16];
	char					stat_rename_str [1024];
	
	/** Register statistics for one queue. The registration is only	**/
	/** made if the queue is actually used.							**/
	FIN (ams_atm_sw_queue_stats_register (qinfo_ptr));

	if (qinfo_ptr == OPC_NIL)
		FOUT;	
	
	/* Determine the stat annotation string for this queue			*/
	ams_atm_sw_get_stat_annotation_string (qinfo_ptr, port_num, stat_annotation_str);
	
	/* Determine the queueing scheme set on this port				*/
	oms_qm_queuing_scheme_name_get (qinfo_ptr->parent_queue_pool_ptr->qmgmt_info_ptr->queue_processing_scheme, queue_scheme);
	
	/*** Initialize stathandles updated by the QM package ***/

	/* Initialize stathandle for Buffer Usage (packets)	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Buffer Usage (packets)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat	 	*/
	sprintf (stat_rename_str, "%s Buffer Usage (packets) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Buffer_Size_Packets, stat_handle);
	
	
	/* Initialize stathandle for Buffer Usage (bytes) 	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Buffer Usage (bytes)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Buffer Usage (bytes) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Buffer_Size_Bytes, stat_handle);
	
	
	/* Initialize stathandle for queuing delay.	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Queuing Delay (sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Queuing Delay (sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Buffer_Queuing_Delay, stat_handle);
	

	/* Initialize stathandle for queuing delay deviation.	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Queue Delay Deviation (sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Queue Delay Deviation (sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Queuing_Delay_Jitter, stat_handle);
	
	/* Initialize stathandle for traffic dropped (packets/sec).	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Traffic Dropped (packets/sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Traffic Dropped (packets/sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Traffic_Dropped_Pps, stat_handle);
	
	/* Initialize stathandle for traffic dropped (bits/sec).	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Traffic Dropped (bits/sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Traffic Dropped (bits/sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Traffic_Dropped_Bps, stat_handle);

	
	/* Initialize stathandle for traffic sent.	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Traffic Sent (packets/sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Traffic Sent (packets/sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Traffic_Sent_Pps, stat_handle);
	
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Traffic Sent (bits/sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Traffic Sent (bits/sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Traffic_Sent_Bps, stat_handle);

	
	/* Initialize stathandle for traffic received.	*/
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Traffic Received (packets/sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Traffic Received (packets/sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Traffic_Rcvd_Pps, stat_handle);
	
	stat_handle = Oms_Dim_Stat_Reg (my_id, "ATM Switch", "Traffic Received (bits/sec)", stat_annotation_str, OPC_STAT_LOCAL);
	
	/* Get the stat_rename_str and rename the stat    	*/
	sprintf (stat_rename_str, "%s Traffic Received (bits/sec) %s", queue_scheme, stat_annotation_str);
	Oms_Dim_Stat_Rename (stat_handle, stat_rename_str);
	
	oms_qm_statistic_set (qinfo_ptr, OmsC_Qm_Traffic_Rcvd_Bps, stat_handle);
	
	/* Set the flag that the stats are registered */
	qinfo_ptr->stats_regd = OPC_TRUE;
	
	FOUT;
	}

static void					
ams_atm_sw_bgutil_dequeue_schedule (Packet* PRG_ARG_UNUSED (pkptr), 
	OmsT_Qm_Queue_Pool* PRG_ARG_UNUSED (pool_ptr), double time)
	{
	
	/** This function is a cover function used by bgutil to schedule   **/
	/** the interrupt for dequeing the packet						   **/
	FIN (ams_atm_sw_bgutil_dequeue_schedule (pkptr, pool_ptr, intrpt_time));
	
	/* Schedule the interrupt with the slot offset of 1					*/
	/* We will not take into account the time provided to us because 	*/
	/* this time signifies the time it will take to transmit the pkt.   */
	/* It works on the assumption that we are scheduling the interrupt 	*/
	/* when the packet has already been extracted. This happens in IP 	*/
	/* not in ATM, where we extract the packet after the intrpt occurs	*/
	ams_atm_sw_cell_dequeue_schedule (time, port_value, 0.0);
	
	FOUT;
	}

static double
ams_atm_sw_next_cell_send_time_find (Packet * PRG_ARG_UNUSED (pkptr), 
	OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info), 
	OmsT_Qm_Queue_Pool* sel_pool_ptr, int q_index)				
	{
	int			slot_offset, final_slot_offset;
	double		slot_credit;
	double		assoc_slot_credit;
	int			assoc_slot_offset;	
	int			final_slot_credit;
	char		disp_string [512];	
	double		extra_time_for_next_cell_send = 0.0;
	int			i, j;
	Boolean		slot_offset_init = OPC_FALSE;
	
	AtmT_Queue_Configuration *queue_config_ptr = OPC_NIL;
	AtmT_Port_Desc*		temp_pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*		temp_vp_ptr = OPC_NIL;
	AtmT_VC_Desc*		temp_vc_ptr = OPC_NIL;
	AtmT_ABR_Parms*		final_abr_parms = OPC_NIL;	
	OmsT_Qm_Queue_Info* qinfo_ptr = OPC_NIL;
	
	FIN (ams_atm_sw_next_cell_send_time_find (<args>));
	
	/* Cache the queue configuration pointer    */
	if (sel_pool_ptr->attributes_ptr->pool_type == AtmT_Per_VC_Pool)
		{
		/* This is a Per VC sub pool            */ 
		queue_config_ptr = (AtmT_Queue_Configuration *)
			sel_pool_ptr->attributes_ptr->queue_configuration[0];
		}
	else
		{
		/* This is not a per VC sub pools       */ 
		queue_config_ptr = (AtmT_Queue_Configuration *)
			sel_pool_ptr->attributes_ptr->queue_configuration[q_index];
		}

	/* Cell is not enqueued in a per-VC ABR queue */
	if ((queue_config_ptr->the_class != AMSC_QOS_CLASS_ABR) ||
		((queue_config_ptr->the_class == AMSC_QOS_CLASS_ABR) && 
		 (queue_config_ptr->vc_id_ptr == OPC_NIL)))
		{
		/* If a packet is in service, wait for the same */
		/* to complete. Else dequeue this packet at the	*/
		/* earlier slot boundary and block the processor*/
		/* until the end of packet service completion.	*/
		
		/* Follow default behavior */
		FRET (ATMC_VALUE_UNASSIGNED);
		}

	/* Cache the cell buffer pointer for ease	*/
	qinfo_ptr = sel_pool_ptr->queue_info_parray[q_index];

	/* If this is a per VC ABR buffer, verify the time to send. The time to	*/
	/* send may be controlled by ABR rules and it may not be immediately.	*/
	if (queue_config_ptr->vc_id_ptr != OPC_NIL)
		{
		/* Obtain the port description pointer	*/
		if ((temp_pdesc_ptr = &atm_state_ptr-> 
			port_data.port_array [queue_config_ptr->vc_id_ptr [q_index]->port]) == OPC_NIL)
			ams_atmsw_error ("Invalid port description pointer", 
				"Attempting to reactivate scheduler", OPC_NIL);
					
		/* Obtain the VP pointer for this port	*/
		if ((temp_vp_ptr = &temp_pdesc_ptr->
			vp_data.vp_array [queue_config_ptr->vc_id_ptr [q_index]->vpi]) == OPC_NIL)
			ams_atmsw_error ("Invalid VP pointer", "Attempting to reactivate scheduler", OPC_NIL);
				
		/* Obtain the VC pointer for this VC	*/
		temp_vc_ptr = temp_vp_ptr->vc_array [queue_config_ptr->vc_id_ptr [q_index]->vci];
		if (temp_vc_ptr == OPC_NIL)
			ams_atmsw_error ("Invalid VC pointer", "Attempting to reactivate scheduler", OPC_NIL);
	
		/* If the turnaround flag is set or if there are cells, the 	*/
		/* slot offset must be calculated for transmitting from this	*/
		/* buffer. The time to send may not fall at a slot boundary		*/
		/* Since the slot offset is rounded up, a slot credit is 		*/
		/* accumulated to offset the loss in rounding up				*/
		if (((temp_vc_ptr->abr_parms != OPC_NIL) && (temp_vc_ptr->abr_parms->turn_around)) ||
			((int) oms_buffer_num_packets_get (qinfo_ptr->buffer_handle) > 0))
			{
			/* Compute the offset in number	of cell slots	*/
			slot_offset = ams_atm_sw_compute_slot_offset (
				temp_vc_ptr->abr_parms->time_to_send, temp_pdesc_ptr->cell_tx_delay);
					
			/* Compute the amount of slot credit */
			slot_credit = ams_atm_sw_compute_slot_credit (
				slot_offset, temp_vc_ptr->abr_parms->time_to_send, temp_pdesc_ptr->cell_tx_delay);
					
			/* Print some debugging information	*/
			if (LTRACE_SCHEDULER_ACTIVE)
				{
				sprintf (disp_string, 
					"Computed slot offset: %d, slot credit: %f (Per VC Buffer)", 
					slot_offset, slot_credit);
				op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
				}
				
			/* Check the computed slot offset with any previous value	*/
			/* and take the least one. The reason for this is that the	*/
			/* scheduler needs to be reactivated at the earliest time	*/
			/* necessary from all the VC's belonging to this port		*/
			if ((slot_offset < temp_pdesc_ptr->least_slot_offset) ||
				(temp_pdesc_ptr->least_slot_offset == ATMC_CELL_OFFSET_INIT))
				{
				temp_pdesc_ptr->least_slot_offset = assoc_slot_offset = slot_offset;
				assoc_slot_credit 	= slot_credit;
				final_abr_parms 	= temp_vc_ptr->abr_parms;
				}			
			}
		}
	
	if (final_abr_parms == OPC_NIL)
		{
		/* Check all the VC's in this port for the turnaround flag. If this 		*/
		/* flag is set, then it may be necessary to send a BRM immediately.			*/
		/* Compute the least slot offset from all the VC's							*/
		for (i = 0; i < temp_pdesc_ptr->vp_data.vp_count; i ++)
			{
			/* Obtain the VP pointer and check its validity							*/
			if ((temp_vp_ptr = &temp_pdesc_ptr->vp_data.vp_array [i]) == OPC_NIL)
				{
				ams_atmsw_error ("Invalid VP pointer within port",
					"Attempting to reactivate scheduler", OPC_NIL);
				}

			/* Parse all the VC's within this VP and look for a VC with the 		*/
			/* turnaround flag set to true											*/
			for (j = 0; j < temp_vp_ptr->vc_count; j ++)
				{
				/* Obtain the VC pointer and check its validity						*/
				temp_vc_ptr = temp_vp_ptr->vc_array [j];
				if (temp_vc_ptr == OPC_NIL)
					{
					ams_atmsw_error ("Invalid VC pointer within port",
						"Attempting to reactivate scheduler", OPC_NIL);
					}

				/* Check the turnaround flag only if the ABR parameters have 		*/
				/* already been initialized											*/
				if ((temp_vc_ptr->abr_parms != OPC_NIL) /* && (temp_vc_ptr->abr_parms->turn_around) */)
					{
					/* Compute the nearest time when the scheduler needs to be 		*/
					/* reactivated													*/
	
					/* Compute the offset in number	of cell slots				*/
					slot_offset = ams_atm_sw_compute_slot_offset (
						temp_vc_ptr->abr_parms->time_to_send, temp_pdesc_ptr->cell_tx_delay);
				
					/* Compute the amount of slot credit						*/
					slot_credit = ams_atm_sw_compute_slot_credit (
						slot_offset, temp_vc_ptr->abr_parms->time_to_send, temp_pdesc_ptr->cell_tx_delay);
				
					/* Print some debugging information							*/
					if (LTRACE_SCHEDULER_ACTIVE)
						{
						sprintf (disp_string, 
							"Computed slot offset: %d, slot credit: %f (Per VC Buffer)", 
							slot_offset, slot_credit);
						op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
						}
				
					if (slot_offset_init == OPC_FALSE)
						{
						assoc_slot_offset 	= slot_offset;
						assoc_slot_credit 	= slot_credit;
						final_abr_parms 	= temp_vc_ptr->abr_parms;
						
						slot_offset_init = OPC_TRUE;
						}
					
					/* Check the computed slot offset with any previous value	*/
					/* and take the least one. The reason for this is that the	*/
					/* scheduler needs to be reactivated at the earliest time	*/
					/* necessary from all the VC's belonging to this port		*/
					if (slot_offset < assoc_slot_offset)
						{
						assoc_slot_offset   = slot_offset;
						assoc_slot_credit 	= slot_credit;
						final_abr_parms 	= temp_vc_ptr->abr_parms;
						}		
					} /* end of if -- the turnaround flag is set			 	*/
				} /* end of for -- for all the VCs in this VP				  	*/	
			} /* end of for -- for all the VPs in this port				   		*/	
		} /* if final_abr_parms == OPC_NIL */
	
	
	if (temp_pdesc_ptr->least_slot_offset != ATMC_CELL_OFFSET_INIT)
		{
		/* If there is a per-VC ABR at an end-host, least_slot_offset	*/
		/* will not be ATMC_CELL_OFFSET_INIT. So honor the slot 		*/
		/* offset to achieve rate control of outgoing data.				*/	  	 							
		
		/* Print some debugging information	*/
		if (LTRACE_SCHEDULER_ACTIVE)
			{
			sprintf (disp_string, "Existing credit: %f Accumulated slot credit: %f", \
				final_abr_parms->slot_credit, final_abr_parms->slot_credit + assoc_slot_credit);
			op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
			}

		/* Update the total amount of credit */
		final_abr_parms->slot_credit += assoc_slot_credit;

		/* If the amount of credit has exceeded one slot*/
		/* the credit can be utilized. Decrement this	*/
		/* credit from the slot offset to utilize the 	*/
		/* gain in credit. This improves performance	*/
		/* over a period of time due to the gain in 	*/
		/* credit and offsets the loss in rounding off	*/
		if (final_abr_parms->slot_credit > 1.0)
			{
			final_slot_credit = final_abr_parms->slot_credit;
			assoc_slot_offset -= final_slot_credit;
			final_abr_parms->slot_credit -= final_slot_credit;

			/* Print some debugging information	*/
			if (LTRACE_SCHEDULER_ACTIVE)
				{
				sprintf (disp_string, "Used slot credit: %f", final_abr_parms->slot_credit);
				op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
				}

			/* Subtract the used credit from the time to send */
			final_abr_parms->time_to_send -= (final_slot_credit * temp_pdesc_ptr->cell_tx_delay);
			}

		/* Assign the final return values	*/
		temp_pdesc_ptr->least_slot_offset = final_slot_offset = assoc_slot_offset;
		
		/* Print some debugging information	*/
		if (LTRACE_SCHEDULER_ACTIVE)
			{
			sprintf (disp_string, "Absolutely final slot offset: %d", final_slot_offset);
			op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
			}
	
		if (final_slot_offset == 1)
			{
			/* Ignore the calculations done as we will always introduce */
			/* a slot offset of 1 during dequeue_time_get.				*/
			extra_time_for_next_cell_send = 0.0;
			}
		else
			{
			extra_time_for_next_cell_send = final_slot_offset * pdesc_ptr->cell_tx_delay;
			}
		
		FRET (extra_time_for_next_cell_send);
		}
	else
		{
		/* Do not consider the cell offset */
		FRET (ATMC_VALUE_UNASSIGNED);
		}
	}



static void
ams_atm_sw_extract_and_send_immediate (OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Queue_Pool* pool_ptr, OmsT_Qm_Queue_Info* q_info_ptr, 
	int queue_index, Boolean abr_vc_flag)
	{
	Packet*		atm_cell_pkptr;
	double		svc_compl_time, pkt_deq_t, deq_delay;
	double		extra_time_for_next_cell_send, svc_compl_delay;
	
	FIN (ams_atm_sw_extract_and_send_immediate (<args>));
	
	/* Extract packet and update statistics */
	atm_cell_pkptr = oms_qm_packet_extract_handler (qm_info, 
		q_info_ptr, queue_index, &svc_compl_time, &pkt_deq_t);
	
	/* QM client should send this packet out immediately */
	qm_info->sending_packet_ptr = atm_cell_pkptr;		
	qm_info->processor_busy = OPC_TRUE;	
	qm_info->prev_pkt_dequeue_time = pkt_deq_t;

	/* Find the earliest time to send next packet.	*/
	if (abr_vc_flag)
		{
		extra_time_for_next_cell_send = ams_atm_sw_next_cell_send_time_find (
			atm_cell_pkptr, qm_info, pool_ptr, queue_index);
		
		if (extra_time_for_next_cell_send != ATMC_VALUE_UNASSIGNED)
			svc_compl_delay = pkt_deq_t + extra_time_for_next_cell_send;
		else
			svc_compl_delay = 0.0;
		}
	else
		{
		svc_compl_delay = 0.0;
		}
			
	/* Block the processor until packet service completes */	
	ams_atm_sw_cell_dequeue_schedule (svc_compl_time, port_value, svc_compl_delay);

	/* Compute the time difference between actual packet dequeue*/
	/* time and current enqueue time. This difference is usually*/
	/* the time taken to wait for the nearest slot boundary.	*/
	deq_delay = pkt_deq_t - curr_sim_time;
	
	/* Process & transmit the cell after deq_delay */
	ams_atm_sw_transmit_cell (q_info_ptr, atm_cell_pkptr, port_value, 
		deq_delay, OPC_FALSE /*is_new_rm_cell*/);

	FOUT;
	}	


static void
ams_atm_sw_extract_and_send (void)
	{
	Packet*				atm_cell_pkptr;
	double				svc_compl_time, pkt_deq_t;
	OmsT_Qm_Info* 		qm_info;
	OmsT_Qm_Queue_Pool* pool_ptr;
	int 				queue_index;
	AtmT_Port_Desc*     temp_pdesc_ptr 	= OPC_NIL;
	
	FIN (ams_atm_sw_extract_and_send (<args>));
	
	/* Dequeue the cell from the output port buffers	*/
	temp_pdesc_ptr 	= &atm_state_ptr->port_data.port_array [port_value];
	qm_info			= temp_pdesc_ptr->qm_info;
	pool_ptr 		= qm_info->child_queue_pool_ptr;
	queue_index 	= pool_ptr->queue_to_service;
	
	/* Select the next queue for service and dequeue it */
	Oms_Qm_Packet_Dequeue (&pool_ptr, &queue_index, &svc_compl_time, &pkt_deq_t); 

	atm_cell_pkptr = qm_info->sending_packet_ptr;

	if ((qm_info->signal == OmsC_Qm_Dequeue_Packet) &&
		(atm_cell_pkptr != OPC_NIL))
		{
		/* Declare block variables */
		double	extra_time_for_next_cell_send, svc_compl_delay;

		/* Get the input port information if the cell 	*/
		/* came from the ATM_trans module				*/
		ams_atm_sw_obtain_input_port (atm_cell_pkptr);
		
		/* Transmit the cell to the transmitter */
		ams_atm_sw_transmit_cell (pool_ptr->queue_info_parray[queue_index], 
			atm_cell_pkptr, port_value, 0 /*send_delay */,
			OPC_FALSE /*is_new_rm_cell*/);
	
		/* ABR rate limiter may introduce extended service time */
		extra_time_for_next_cell_send = ams_atm_sw_next_cell_send_time_find (
			atm_cell_pkptr, qm_info, pool_ptr, queue_index);

		/* Block the processor for extra time after service	*/
		/* completion if the rate limiter in ABR is active.	*/		
		if (extra_time_for_next_cell_send == ATMC_VALUE_UNASSIGNED)
			svc_compl_delay = 0.0;
		else
			svc_compl_delay = curr_sim_time + extra_time_for_next_cell_send;
	
		/* Block the processor until packet service completes */
		ams_atm_sw_cell_dequeue_schedule (svc_compl_time, port_value,
			svc_compl_delay);	
   
		qm_info->prev_pkt_dequeue_time = curr_sim_time;
	
		if (LTRACE_ATM_QOS)
			ams_atm_sw_print_qscheme_info (pool_ptr);
		}
	else if (qm_info->signal == OmsC_Qm_Dequeue_Abort)
		{
		/* We need to apply ABR rules in this case		*/
		ams_atm_sw_apply_abr_source_rules_for_all_vc (temp_pdesc_ptr, port_value); 
		}
	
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
	void ams_atm_sw_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_sw_v3_init (int * init_block_ptr);
	void _op_ams_atm_sw_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_sw_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_sw_v3_alloc (VosT_Obtype, int);
	void _op_ams_atm_sw_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_sw_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_sw_v3 ());

		{
		/* Temporary Variables */
		/* Stored event information			*/
		Boolean						stored_event_flag  = OPC_FALSE;
		AmsT_Event_Info*			event_ptr 		   = OPC_NIL;
		
		/* Traffic contract values for ABR	*/
		double						pcr = 0.0;
		double						mcr = 0.0;
		
		/* Event variables					*/
		int							intrpt_type 	= OPC_INT_INVALID;
		int							intrpt_code 	= OPC_INT_INVALID;
		int							intrpt_strm 	= OPC_INT_INVALID;
		
		/* RM cell variables				*/
		int							CI, NI, BN;
		double						ER, CCR, MCR;
		Boolean						cell_destination = OPC_FALSE;
		Boolean						cell_source    	= OPC_FALSE;
		
		/* Packet pointers					*/
		Packet*						payload_pkptr 	= OPC_NIL;
		Packet*						atm_cell_pkptr 	= OPC_NIL;
		
		/* Pointer to fields within cells	*/
		AtmT_Frame_Fields*			pk_fd_ptr		= OPC_NIL;
		
		/* Strings for displaying errors	*/
		char						disp_string [512];
		
		/* ATM cloud Related Paramters */
		int							stream_index	= OPC_INT_INVALID;
		double						tx_delay 		= 0.0;
		double						latency 		= 0.0;
		
		/* Oms related variables */
		OmsT_Qm_Queue_Pool*   		pool_ptr 		= OPC_NIL;
		OmsT_Qm_Info*				qm_info			= OPC_NIL;
		OmsT_Qm_Queue_Info*			q_info_ptr 		= OPC_NIL;
		Ici*						qos_ici_ptr 	= OPC_NIL;
		
		int							queue_index 	= 0;
		double						pkt_deq_t 		= 0.0;
		double						extra_time_for_next_cell_send = 0.0;
		Boolean						dequeue_ok = OPC_FALSE;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_sw_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "Init", "ams_atm_sw_v3 [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Init enter execs]", state0_enter_exec)
				{
				/*********************************************************/
				/** This state initializes the ATM process by reading	**/
				/** the attribute values, allocating and initializing	**/
				/** the required data structures, and obtaining other	**/
				/** values needed for proper operation of the ATM		**/
				/** process.											**/
				/*********************************************************/
				
				/*	Initialize AMS module IDs and stream indices		*/
				ams_atm_sw_mod_sv_init ();
				
				/* Initialize Cloud Related Parameters if the 			*/
				/* surrounding node is an ATM cloud.					*/
				ams_atm_sw_cloud_sv_init ();
				
				/* Register the functions used by the OMS for buffer   	*/
				/* management											*/
				ams_qm_functions_register ();
				
				/* Initialize the notification log function	*/
				ams_atm_notification_log_init ();
				
				
				/* Register these particular functions in here as these	*/
				/* functions are static in this process model          	*/
				OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Enqueue_Test_Func] =
					(OmsT_Qm_Arch_Void_Func ) ams_atm_sw_packet_enqueue_test;
				
				OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Dequeue_Test_Func] =
					(OmsT_Qm_Arch_Void_Func ) ams_atm_sw_packet_dequeue_test;
				
				OmsI_Arch_Specific_Func_Table [OmsC_Qm_ATM][OmsC_Qm_Dequeue_Schedule_Func] =
					(OmsT_Qm_Arch_Void_Func ) ams_atm_sw_bgutil_dequeue_schedule;
				
				/* Create the neighbor data structure and send out		*/
				/* notifications to neighbors that this is a switch		*/
				nbr_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (nbr_data_ptr, AMSC_MTYPE_ATM_SWITCH);
				
				/* Initialize the list that may be used to store event	*/
				/* information, in the case that events occur prior to	*/
				/* completion of the neighbor notify protocol			*/
				op_prg_list_init (&stored_event_list);
				stored_event_pending = OPC_FALSE;
				
				/* Initialize statistic handles							*/
				ams_atm_sw_initialize_stats ();
				
				/* Create a list to store packets while they undergo	*/
				/* the switch fabric delay								*/
				pkt_list = op_prg_list_create ();
				if (pkt_list == OPC_NIL)
					{
					ams_atmsw_error ("Unable to create list to store packets",
						OPC_NIL, OPC_NIL);
					}
				
				/* Create a list to store call information as new calls */
				/* are initiated										*/
				call_info_lptr = op_prg_list_create ();
				if (call_info_lptr == OPC_NIL)
					{
					ams_atmsw_error ("Unable to create list to store call information",
						OPC_NIL, OPC_NIL);
					}
				
				/* Create a list to store queue information for cells	*/
				/* being enqueued										*/
				queue_info_lptr = op_prg_list_create ();
				if (queue_info_lptr == OPC_NIL)
					{
					ams_atmsw_error ("Unable to create list to store queue index information",
						OPC_NIL, OPC_NIL);
					}
				
				/* Check to see if there is the possibility of background utilization 	*/
				/* traffic.																*/
				if (oms_basetraf_set_bgutil_for_demands())
					do_bgutil = OPC_TRUE;	
				else
					do_bgutil = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (Init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "Init", "ams_atm_sw_v3 [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "Init", "Config", "tr_6", "ams_atm_sw_v3 [Init -> Config : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Wait", state1_enter_exec, "ams_atm_sw_v3 [Wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_atm_sw_v3")


			/** state (Wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Wait", "ams_atm_sw_v3 [Wait exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Wait exit execs]", state1_exit_exec)
				{
				/*****************************************************************/
				/** This process was just woken up to handle an event. 			**/
				/** There are several possible scenerios:						**/
				/** 1. The event is a standard interrupt, and this event is		**/
				/**		to be handled directly since no stored events are		**/
				/** 		pending.											**/
				/** 2. The event is a self interrupt, and is a notification		**/
				/** 		that there is a stored event that is to be handled.	**/
				/** 3. The event is a standard interrupt, but this event is 	**/
				/** 		to be stored, since other stored events are pending.**/
				/*****************************************************************/
				
				/* Set the current simulation time.	*/
				curr_sim_time = op_sim_time ();
				
				/* Use the size of the stored event list as a quick check	*/
				/* to verify if this might be a stored event interrupt or	*/
				/* an actual direct event.									*/
				stored_event_flag = OPC_FALSE;
				if (stored_event_pending == OPC_FALSE)
					{
					/* This is a direct event.  Obtain the interrupt info.	*/
					/* This is case 1 described above.  Don't bother to get	*/
					/* the interrupt source, since we don't use that here.	*/
					intrpt_type 	= op_intrpt_type ();
					if (intrpt_type == OPC_INTRPT_STRM)
						{
						intrpt_strm  = op_intrpt_strm ();
						
						/* Reset the state information relating to the	*/
						/* input parameters for the cell.				*/
						ams_atm_sw_reset_input_port ();
						}
					
					else intrpt_code = op_intrpt_code ();
					} 
				else
					{
					/* There is at least one stored event to be handled.	*/
					/* Determine if this is a stored event notification		*/
					/* (case 2) or an event that needs to be stored until	*/
					/* the previously stored events are handled (case 3).	*/
					if ((op_intrpt_type () == OPC_INTRPT_SELF) &&
						(op_intrpt_code () == AMSC_ATM_STORED_EVENT))
						{
				        /* This is a stored event notification (case 2).	*/
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				            op_prg_odb_print_major (pid_string, 
								"Executing event from the stored-event list.", OPC_NIL);
							}
				
						/* Obtain the event from the stored event list.		*/
						event_ptr = ams_event_remove (&stored_event_list);
						
						/* Extract the event information.  Don't bother to	*/
						/* get the interrupt source, since we don't use it.	*/
						intrpt_type 	= event_ptr->intrpt_type;
						intrpt_strm 	= event_ptr->intrpt_strm;
						intrpt_code 	= event_ptr->intrpt_code;	
				
						/* Deallocate the event data structure. 			*/
						op_prg_mem_free (event_ptr);
				
						/* If there are more pending stored events, schedule*/
						/* a self interrupt to signal the next event.		*/
						if (op_prg_list_size (&stored_event_list) > 0)
							{
							/* Schedule the next stored event interrupt. 	*/
							evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
							if (op_ev_valid (evh) == OPC_FALSE)
								ams_atmsw_error ("Unable to schedule self interrupt for stored event.", 
									OPC_NIL, OPC_NIL);
							}
						else
							{
							/* There are no more stored events. 			*/
							stored_event_pending = OPC_FALSE;
							}
						}
					else
						{
						/* The event must be stored (case 3). Call the 		*/
						/* procedure that stores the event information.		*/
						ams_event_store (&stored_event_list);
				        stored_event_flag = OPC_TRUE;
				
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				            op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
							}
						}
					}
				
				if (ENDSIM)
					{
					if (CALL_INFO_PRINT)
						ams_atm_sw_print_call_information ();
					if (QUEUE_INFO_PRINT)
						ams_atm_sw_print_queue_information ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (Wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (END_FABRIC_DELAY)
			FSM_TEST_COND (CELL_TRANSMIT)
			FSM_TEST_COND (!ATM_CLOUD && CELL_ARRIVAL)
			FSM_TEST_COND (EVENT_STORED)
			FSM_TEST_COND (ENDSIM)
			FSM_TEST_COND (ATM_CLOUD && CELL_ARRIVAL)
			FSM_TEST_LOGIC ("Wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 6, state6_enter_exec, ;, "END_FABRIC_DELAY", "", "Wait", "Enqueue", "tr_34", "ams_atm_sw_v3 [Wait -> Enqueue : END_FABRIC_DELAY / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "CELL_TRANSMIT", "", "Wait", "Dequeue", "tr_36", "ams_atm_sw_v3 [Wait -> Dequeue : CELL_TRANSMIT / ]")
				FSM_CASE_TRANSIT (2, 8, state8_enter_exec, ;, "!ATM_CLOUD && CELL_ARRIVAL", "", "Wait", "Cell_Arrival", "tr_42", "ams_atm_sw_v3 [Wait -> Cell_Arrival : !ATM_CLOUD && CELL_ARRIVAL / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, ;, "EVENT_STORED", "", "Wait", "Wait", "tr_70", "ams_atm_sw_v3 [Wait -> Wait : EVENT_STORED / ]")
				FSM_CASE_TRANSIT (4, 1, state1_enter_exec, ;, "ENDSIM", "", "Wait", "Wait", "tr_410", "ams_atm_sw_v3 [Wait -> Wait : ENDSIM / ]")
				FSM_CASE_TRANSIT (5, 9, state9_enter_exec, ;, "ATM_CLOUD && CELL_ARRIVAL", "", "Wait", "Cloud", "tr_412", "ams_atm_sw_v3 [Wait -> Cloud : ATM_CLOUD && CELL_ARRIVAL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Config) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "Config", state2_enter_exec, "ams_atm_sw_v3 [Config enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"ams_atm_sw_v3")


			/** state (Config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "Config", "ams_atm_sw_v3 [Config exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Config exit execs]", state2_exit_exec)
				{
				/*********************************************************/
				/** This state receives and processes the neighbor 		**/
				/** notification interrupt. The ATM state structure is	**/
				/** obtained and various parameters relating to the 	**/
				/** surrounding neighbors are initialized. If this is	**/
				/** not a neighbor notification, the event is stored 	**/
				/** for later processing								**/
				/*********************************************************/
				
				/* Set the current simulation time.	*/
				curr_sim_time = op_sim_time ();
				
				if (NEIGHBOR_NOTIFY)
					{
					/* Print some debugging information				*/
					if (LTRACE_ACTIVE)
						{
					   	op_prg_odb_print_major (pid_string, 
							"Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification				*/
					ams_neighbor_interrupt_handle (nbr_data_ptr, 
						ams_atm_sw_nbr_intrpt_proc, OPC_NIL);
					}
				else
					{
					/* This is not a neighbor notification, so		*/
					/* store the pertinent information for later	*/
					ams_event_store (&stored_event_list);
				
					/* Schedule self interrupt, if this is the		*/
					/* first event to be stored.					*/
					if (stored_event_pending == OPC_FALSE)
						{
						/* Note that events are now pending			*/
						stored_event_pending = OPC_TRUE;
				
						/* Schedule the next stored event interrupt.*/
						evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
						if (op_ev_valid (evh) == OPC_FALSE)
							ams_atmsw_error ("Unable to schedule next stored event interrupt.", 
								OPC_NIL, OPC_NIL);
						}
					
					/* Print some debugging information				*/
					if (LTRACE_ACTIVE)
						{
				        op_prg_odb_print_major (pid_string, 
							"Storing event for later execution.", OPC_NIL);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (Config) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Config trans conditions]", state2_trans_conds)
			FSM_INIT_COND (!NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Config")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "!NOTIFY_COMPLETE", "", "Config", "Config", "tr_9", "ams_atm_sw_v3 [Config -> Config : !NOTIFY_COMPLETE / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ams_atm_sw_bw_stat_handles_init ();, "default", "ams_atm_sw_bw_stat_handles_init ()", "Config", "Wait", "tr_7", "ams_atm_sw_v3 [Config -> Wait : default / ams_atm_sw_bw_stat_handles_init ()]")
				}
				/*---------------------------------------------------------*/



			/** state (VD/D) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "VD/D", state3_enter_exec, "ams_atm_sw_v3 [VD/D enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [VD/D enter execs]", state3_enter_exec)
				{
				/*********************************************************/
				/** Destination rules are applied on all ABR VC's if 	**/
				/** this is the cell destination or if VSVD is ON. The	**/
				/** rules are documented in the ATM Forum Traffic 		**/
				/** Management Specification Version 4.0				**/
				/*********************************************************/
				if (ABR_VC)
					{
					/* Obtain the PCR and MCR values within the		*/
					/* traffic contract for this ABR VC				*/
					pcr = call_dsptr->traf_contract_ptr->calling_ctd.src_traf_desc.pcr;
					mcr = call_dsptr->traf_contract_ptr->calling_ctd.src_traf_desc.mcr;
				
					/* Destination rules are applied on RM cells	*/
					/* Information within the RM cell is stored		*/
					/* in temporary variables for ease of computing	*/
					if (rm_cell_flag)
						{
						/* This is an RM cell, obtain the payload	*/
						/* portion of this packet					*/
						op_pk_nfd_get (atm_cell_pkptr, "payload", &payload_pkptr);
				
						/* Access the fields of the RM cell			*/
						op_pk_nfd_access (payload_pkptr, "fields", &pk_fd_ptr);
				
						/* Obtain the fields within the RM cell and	*/
						/* cache the values within local variables	*/
						/* for easy comparison						*/
						direc = pk_fd_ptr->DIR;
						CI = pk_fd_ptr->CI;
						NI = pk_fd_ptr->NI;
						BN = pk_fd_ptr->BN;
						ER = pk_fd_ptr->ER;
						CCR = pk_fd_ptr->CCR;
						MCR = pk_fd_ptr->MCR;
				
						switch (direc)
							{
							case (AMSC_DIR_FORWARD):
								{
								/* The RM cell is an FRM. Destination rule 3 is		*/
								/* applied on the RM. The turnaround flag is set 	*/
								/* so that a BRM cell will be returned in the next	*/
								/* scheduler cycle									*/
				
								/* Specify the debug string used for tracing ABR	*/
								sprintf (debug_string, "abr_rules_port_%d", input_port);
				
								/* Print some debugging information					*/
								if (LTRACE_ABR_ACTIVE)
									{
									sprintf (disp_string, "Received FRM cell on input port %d", input_port);
									op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
									}
				
								/* This is an FRM cell. The source rule 12 has been	*/
								/* omitted. Destination rule 3 is applied below		*/
								/* Assign turnaround parameters for the BRM cell 	*/
								/* that will be sent in reply to this FRM cell		*/
								input_vc_ptr->abr_parms->ccr_ta = CCR;
								input_vc_ptr->abr_parms->er_ta = ER;
								input_vc_ptr->abr_parms->mcr_ta = MCR;
								input_vc_ptr->abr_parms->CI_TA = CI;
								input_vc_ptr->abr_parms->NI_TA = NI;
								input_vc_ptr->abr_parms->turn_around = OPC_TRUE;
				
								/* Set the time to send within the VC information	*/
								/* This implies that a cell can be sent immediately	*/
								input_vc_ptr->abr_parms->time_to_send = curr_sim_time;
								
								/* Update the CCR value								*/
								vc_ptr->abr_parms->ccr_frm = CCR;
						
								break;
								}
							case (AMSC_DIR_REVERSE):
								{
								/* A BRM cell has been received. Destination rules	*/
								/* for the BRM are applied. The parameters from the	*/
								/* BRM are read in and the ACR value is adjusted	*/
								/* based on the input parameters					*/
				
								/* Specify the debug string used for tracing ABR	*/
								sprintf (debug_string, "abr_rules_port_%d", input_port);
				
								/* Print some debugging information */
								if (LTRACE_ABR_ACTIVE)
									{
									sprintf (disp_string, "Received BRM cell on input port %d with ER %f", input_port, ER);
									op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
									}
				
								/* The ACR value is reduced in event of congestion.	*/
								/* If there is no congestion and the BRM indicates	*/
								/* that it is ok to increase the ACR, the ACR is 	*/
								/* increased 										*/
								if (CI == 1)
									{
									/* There is a congestion indication, reduce the	*/
									/* ACR value									*/
									input_vc_ptr->abr_parms->acr = 
										input_vc_ptr->abr_parms->acr - (input_vc_ptr->abr_parms->acr * RDF);
				
									/* Print some debugging information				*/
									if (LTRACE_ABR_ACTIVE)
										{
										op_prg_odb_print_minor ("Received congestion indication, reducing ACR", OPC_NIL);
										}
									}
								else 
									{
									/* There is no congestion indication and the 	*/
									/* no increase bit is not set. This implies		*/
									/* that the ACR value can be increased			*/
									if (NI == 0)
										{
										input_vc_ptr->abr_parms->acr = input_vc_ptr->abr_parms->acr + (pcr * RIF);
				
										/* ACR should never exceed PCR. Verify this	*/
										if (input_vc_ptr->abr_parms->acr > pcr)
											{
											input_vc_ptr->abr_parms->acr = pcr;
											}
										}
									}
				
								/* ACR should also never exceed the ER value which	*/
								/* is the feedback generated by intermediate nodes	*/
								if (input_vc_ptr->abr_parms->acr > ER)
									{
									input_vc_ptr->abr_parms->acr = ER;
									}
				
								/* The MCR value is the minimum requested by the	*/
								/* connection and is specified by the traffic		*/
								/* contract. At lease this minimum must be granted	*/
								if (input_vc_ptr->abr_parms->acr < mcr)
									{
									input_vc_ptr->abr_parms->acr = mcr;
									}
				
								/* Record the ACR value for statistics collection	*/
								if (AMSC_ATM_MAX_DIMENSION_INDEX > call_dsptr->call_ref)
									ams_atm_sw_allwd_cell_rate_stat_register_and_write (
										call_dsptr->call_ref, (input_vc_ptr->abr_parms->acr*AMSC_ATM_CELL_SIZE/1000000));
				
								/* The connection can take advantage of the new 	*/
								/* ACR value. Set the time to send for this VC		*/
								if (input_vc_ptr->abr_parms->time_to_send > (curr_sim_time + 1/input_vc_ptr->abr_parms->acr))
									{
									input_vc_ptr->abr_parms->time_to_send = curr_sim_time + 1/input_vc_ptr->abr_parms->acr;					
									}
				
								/* Check for the BECN notification indication flag	*/
								if (BN == 0)
									{
									input_vc_ptr->abr_parms->unack = 0;
									}
								
								
								/* An optional rule states that since the ACR value	*/
								/* may increase, an endsystem may take advantage of	*/
								/* the increase in ACR immediately. This is not		*/
								/* implemented as the rule is optional. The first	*/
								/* cell will not take advantage of the increase but	*/
								/* the second cell onwards will use the new ACR 	*/
								/* normally. Note that this is also a possible		*/
								/* implementation 									*/
				
								break;
								}
							default:
								{
								ams_atmsw_error ("Obtained invalid direction bit in RM cell",
									OPC_NIL, OPC_NIL);
								}
							}
						
						/* Destroy the payload and the BRM cell	*/
				
						/* Destroying the Payload,also destroys the fields structure*/
						/* pointer, carrying information about RM cell fields like	*/
						/* CCR, ER, DIR, NI, CI etc...								*/
						op_pk_destroy (payload_pkptr);
						op_pk_destroy (atm_cell_pkptr);
				
						/* Set the cell packet pointer to NIL	*/
						atm_cell_pkptr = OPC_NIL;
								
						}
					else
						{
						/* A data cell has been received					*/
						/* Specify the debug string used for tracing ABR	*/
						sprintf (debug_string, "abr_rules_port_%d", input_port);
				
						/* Print some debugging information 				*/
						if (LTRACE_ABR_ACTIVE)
							{
							/* op_prg_odb_print_minor ("Received data cell at a virtual destination", OPC_NIL); */
							}
				
						/* Normally, the EFCI bit should be read from the data cell	*/
						/* This functionality is implemented in the translation 	*/
						/* module since some cells may be sent to the ATM layer		*/
						/* directly from there if this is the real destination. If	*/
						/* this is a virtual destination, cells will arrive at the 	*/
						/* switch													*/
						}
				
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (VD/D) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "VD/D", "ams_atm_sw_v3 [VD/D exit execs]")


			/** state (VD/D) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "VD/D", "Source_R1", "tr_21", "ams_atm_sw_v3 [VD/D -> Source_R1 : default / ]")
				/*---------------------------------------------------------*/



			/** state (Source_R1) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "Source_R1", state4_enter_exec, "ams_atm_sw_v3 [Source_R1 enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Source_R1 enter execs]", state4_enter_exec)
				{
				/*********************************************************/
				/** This state obtains the CCR value if the cell is an 	**/
				/** FRM cell arriving on an ABR VC. This is part of the	**/
				/** source endsystem rules for ABR specified in the 	**/
				/** ATM Forum Traffic Management Specification V4.0		**/
				/*********************************************************/
				
				/* If the cell is an FRM cell, update the CCR value	*/
				/* value for the outgoing VC ABR parameters			*/
				if (rm_cell_flag)
					{
					if (direc == AMSC_DIR_FORWARD)
						{
						/* Specify the debug string used for tracing ABR	*/
						sprintf (debug_string, "abr_rules_port_%d", input_port);
				
						/* Print some debugging information			*/
						if (LTRACE_ABR_ACTIVE)
							{
							sprintf (disp_string, "Updating CCR value (%f) from FRM", CCR);
							op_prg_odb_print_major (pid_string, disp_string, OPC_NIL); 
							}
				
						/* Update the CCR value						*/
						vc_ptr->abr_parms->ccr_frm = CCR;
						}
					}
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (Source_R1) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "Source_R1", "ams_atm_sw_v3 [Source_R1 exit execs]")


			/** state (Source_R1) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Source_R1 trans conditions]", state4_trans_conds)
			FSM_INIT_COND (SEND_BRM)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Source_R1")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 7, state7_enter_exec, ;, "SEND_BRM", "", "Source_R1", "Dequeue", "tr_430", "ams_atm_sw_v3 [Source_R1 -> Dequeue : SEND_BRM / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "default", "", "Source_R1", "Fabric Delay", "tr_25", "ams_atm_sw_v3 [Source_R1 -> Fabric Delay : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Fabric Delay) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "Fabric Delay", state5_enter_exec, "ams_atm_sw_v3 [Fabric Delay enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Fabric Delay enter execs]", state5_enter_exec)
				{
				/*********************************************************/
				/** This state schedules fabric delay for the cell. The	**/
				/** cell is stored in a packet list until the end of 	**/
				/** fabric delay. If the fabric delay is zero, the cell	**/
				/** will be directly handled by the buffer management 	**/
				/** process where the cell will be enqueued in an 		**/
				/** output port buffer based on the buffer assignment	**/
				/** or it will be discarded in event of lack of storage	**/
				/** capacity. In case this is an FRM cell, the CCR		**/
				/** will be updated										**/
				/*********************************************************/
				/* If the cell is an FRM cell, update the CCR value	*/
				/* value for the outgoing VC ABR parameters			*/
				if ((rm_cell_flag) && (direc == AMSC_DIR_FORWARD))
					{
					/* Specify the debug string used for tracing ABR	*/
					sprintf (debug_string, "abr_rules_port_%d", input_port);
				
					/* Ensure that the pointer is valid and then 	*/
					/* update the CCR value							*/
					if (vc_ptr->abr_parms != OPC_NIL)
						{
						/* Update the CCR value						*/
						vc_ptr->abr_parms->ccr_frm = ccr_new;
				
						/* Print some debugging information			*/
						if (LTRACE_ABR_ACTIVE)
							{
							sprintf (disp_string, "Updating CCR value (%f) from FRM", ccr_new);
							op_prg_odb_print_major (pid_string, disp_string, OPC_NIL); 
							}
						}
					else
						{
						/* Print some debugging information			*/
						if (LTRACE_ABR_ACTIVE)
							{
							sprintf (disp_string, "Unable to Update CCR value (%f) from FRM", ccr_new);
							op_prg_odb_print_major (pid_string, disp_string, OPC_NIL); 
							}
						}
					}
				
				/* Based on the fabric delay value, schedule a self	*/
				/* interrupt and save the cell in a list until the	*/
				/* delay is complete. If the fabric delay is zero,	*/
				/* go directly to the buffer management section of	*/
				/* this process										*/
				if ((!ZERO_FABRIC_DELAY) && (atm_cell_pkptr != OPC_NIL))
					{
					/* Store the packet at the tail of the list		*/
					op_prg_list_insert (pkt_list, atm_cell_pkptr, OPC_LISTPOS_TAIL);
				
					/* Schedule a self interrupt for the end of 	*/
					/* fabric delay									*/
					op_intrpt_schedule_self (curr_sim_time + fabric_delay, END_FABRIC_DELAY_CODE);
				
					/* Print some debugging information				*/
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, "Scheduling fabric delay for time %f\n", \
							curr_sim_time + fabric_delay);
						op_prg_odb_print_minor (disp_string, OPC_NIL);
						}
				
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (Fabric Delay) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "Fabric Delay", "ams_atm_sw_v3 [Fabric Delay exit execs]")


			/** state (Fabric Delay) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Fabric Delay trans conditions]", state5_trans_conds)
			FSM_INIT_COND (!ZERO_FABRIC_DELAY)
			FSM_TEST_COND (ZERO_FABRIC_DELAY)
			FSM_TEST_LOGIC ("Fabric Delay")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "!ZERO_FABRIC_DELAY", "", "Fabric Delay", "Wait", "tr_49", "ams_atm_sw_v3 [Fabric Delay -> Wait : !ZERO_FABRIC_DELAY / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "ZERO_FABRIC_DELAY", "", "Fabric Delay", "Enqueue", "tr_97", "ams_atm_sw_v3 [Fabric Delay -> Enqueue : ZERO_FABRIC_DELAY / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Enqueue) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "Enqueue", state6_enter_exec, "ams_atm_sw_v3 [Enqueue enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Enqueue enter execs]", state6_enter_exec)
				{
				/*********************************************************/
				/** At the end of fabric delay, the packet is extracted	**/
				/** from the list. Note that if fabric delay was set to **/
				/** zero, the packet would not be in the list. Cell 	**/
				/** information is obtain and a buffer is located based	**/
				/** on the cell information. This state decides whether	**/
				/** the cell can be enqueued or has to be dropped based	**/
				/** on the buffer parameters							**/
				/*********************************************************/
				
				/* Extract the cell from the packet list if the fabric	*/
				/* delay was non-zero. This is indicated by the self	*/
				/* interrupt which would have only been scheduled if	*/
				/* the fabric delay was non-zero						*/
				if (END_FABRIC_DELAY)
					{
					/* Extract the cell from the head of the list */
					atm_cell_pkptr = (Packet*) op_prg_list_remove (pkt_list, OPC_LISTPOS_HEAD);
					if (atm_cell_pkptr == OPC_NIL)
						{
						ams_atmsw_error ("Unable to extract cell from list", 
							OPC_NIL, OPC_NIL);
						}
					
					/* Get the input port information if the cell 	*/
					/* came from the ATM_trans module				*/
					ams_atm_sw_obtain_input_port (atm_cell_pkptr);
					}
				
				/* Obtain relevant information from the cell */
				ams_atm_sw_obtain_cell_information (atm_cell_pkptr);
				
				/* Print some debugging information	*/
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "(Output Port, Output VPI, Output VCI): (%d %d %d)", 
								port_value, vpi_value, vci_value);
					op_prg_odb_print_major (pid_string, "Fabric delay is complete, extracting CELL", 
						disp_string, OPC_NIL);
					}
				
				/* Enqueue the cell. This call will decide if the cell  */
				/* has to be enqueued or not. If enqueue, then it will  */
				/* do it, otherwise it will destroy the cell            */
				/* It will also determine the queue into which the cell */
				/* has to be enqueued.                                  */
				
				/* Create an ici to be associated with this packet */
				qos_ici_ptr = op_ici_create ("ams_qos");
				
				/* Associate it with the packet	*/
				op_pk_ici_set (atm_cell_pkptr, qos_ici_ptr);
				
				qm_info		= pdesc_ptr->qm_info;
				pool_ptr 	= qm_info->child_queue_pool_ptr;
				
				/* Enqueue the packet in its output port queue */
				Oms_Qm_Packet_Process (atm_cell_pkptr, qm_info, 
					ams_atm_sw_classifier, &pool_ptr, &queue_index);
				
				/* Initialize this value */
				extra_time_for_next_cell_send = 0.0;
				
				/* If the processor is not busy, then we can dequeue 	*/
				/* the packet and schedule its sending					*/
				if ((qm_info->signal == OmsC_Qm_Queued_Packet) && (!qm_info->processor_busy))
					{
					/* Cache the queue information */
					q_info_ptr = pool_ptr->queue_info_parray [queue_index];
				
					/* If the interface processor is idle, the packet	*/
					/* is extracted and sent out immediately.			*/
					if (ABR_VC)
						dequeue_ok = ams_atm_sw_packet_dequeue_test (q_info_ptr);
					else
						dequeue_ok = OPC_TRUE;
					
					if (dequeue_ok)
						{		
						ams_atm_sw_extract_and_send_immediate (qm_info, pool_ptr,
							q_info_ptr, queue_index, ABR_VC);		
						}
					}
				else if (ABR_VC && (qm_info->signal == OmsC_Qm_Queued_Packet) && (qm_info->processor_busy))
					{		
					/* Obtain the time for next dequeue using slot boundaries */
					pkt_deq_t = ams_qm_dequeue_time_get (qm_info, 
						curr_sim_time, qm_info->prev_pkt_dequeue_time);
				
					/* Find the earliest time to send next packet.	*/
					extra_time_for_next_cell_send = ams_atm_sw_next_cell_send_time_find (
						atm_cell_pkptr, qm_info, pool_ptr, queue_index);
					
					/* time_to_send_next_cell is applicable for ABR only */
					if (extra_time_for_next_cell_send != ATMC_VALUE_UNASSIGNED)
						{
						/* Schedule an intrpt to wake up scheduler when it is time	*/
						/* to send the next packet. Advance an existing interrupt	*/
						/* if necessary 											*/	
						ams_atm_sw_cell_dequeue_schedule (ATMC_VALUE_UNASSIGNED, 
							port_value, pkt_deq_t + extra_time_for_next_cell_send);
						}
					}
				else if (qm_info->signal == OmsC_Qm_Dropped_Packet)
					{
					/* Retrieve and discard the ICI */
					qos_ici_ptr = op_pk_ici_get (atm_cell_pkptr);
					op_ici_destroy (qos_ici_ptr);
					
					/* Discard the cell	*/
					op_pk_destroy (atm_cell_pkptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (Enqueue) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "Enqueue", "ams_atm_sw_v3 [Enqueue exit execs]")


			/** state (Enqueue) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Enqueue", "Wait", "tr_427", "ams_atm_sw_v3 [Enqueue -> Wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Dequeue) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "Dequeue", state7_enter_exec, "ams_atm_sw_v3 [Dequeue enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Dequeue enter execs]", state7_enter_exec)
				{
				/*********************************************************/
				/** A self interrupt causes this process to wake up		**/
				/** indicating that the transmitter is ready for		**/
				/** the next cell. Dequeue the cell. Apply any ABR 		**/
				/** rules if necessary and transmit the cell. The		**/
				/** scheduler is reactivated if there are more cells	**/
				/** waiting to be transmitted. The interrupt code		**/
				/** indicates the port that is ready to transmit		**/
				/*********************************************************/
				
				if (intrpt_type == OPC_INTRPT_SELF) 
					{
					/* The port value where the cell needs to be sent	*/
					/* is the same as the interrupt code				*/
					port_value = op_intrpt_code ();
					}
				
				/* Dequeue next packet as per queuing scheme	*/
				/* send it to the transmitter and schedule an	*/
				/* interrupt on service completion.				*/
				ams_atm_sw_extract_and_send ();
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (Dequeue) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "Dequeue", "ams_atm_sw_v3 [Dequeue exit execs]")


			/** state (Dequeue) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Dequeue", "Wait", "tr_37", "ams_atm_sw_v3 [Dequeue -> Wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Cell_Arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "Cell_Arrival", state8_enter_exec, "ams_atm_sw_v3 [Cell_Arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Cell_Arrival enter execs]", state8_enter_exec)
				{
				/*********************************************************/
				/** This event indicates that a cell has arrived		**/
				/** either from the ATM layer or the ATM translation	**/
				/** module. Information about the cell is obtained		**/
				/** from the cell header								**/
				/*********************************************************/
				
				/* Obtain the incoming cell and extract input and output */
				/* port information 									 */
				atm_cell_pkptr = ams_atm_sw_cell_arrival_handle (intrpt_strm, intrpt_type);
				
				if (record_atm_vc_shandle == OPC_TRUE)
					{
					/* This node is a source of a connection	*/
					/* on an ingress or egress NNI switch.		*/
					/* The ATM VC Statustics need to be 		*/
					/* recorded on this node.					*/
					ams_atm_vc_load_stat_write (atm_state_ptr, layer_module_id, do_bgutil, 
						call_dsptr, atm_cell_pkptr, atm_connection_handle, port_value);
					}
				 
				/* If this is an ABR VC, verify the cell 		*/
				/* destination. Destination ABR rules will be	*/
				/* applied in such a case. Note that this is 	*/
				/* only for non-signaling cells				*/
				if (!SIG_CELL && ABR_VC)
					{
					/* Verify if this is the cell destination	*/
					cell_destination = ams_atm_sw_verify_cell_dest (atm_cell_pkptr);
				
					/* If the ERICA feedback scheme is ON, 		*/
					/* update input parameters for this VC		*/
					if (ERICA)
						{
						/* Update the input parameters for ERICA*/
						ams_atm_sw_update_input_parms ();
						}
					}
				
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (Cell_Arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "Cell_Arrival", "ams_atm_sw_v3 [Cell_Arrival exit execs]")


			/** state (Cell_Arrival) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Cell_Arrival trans conditions]", state8_trans_conds)
			FSM_INIT_COND (LK_TRAF && VSVD_ON && !SIG_CELL)
			FSM_TEST_COND (APP_TRAFFIC && !SIG_CELL)
			FSM_TEST_COND ((LK_TRAF && !VSVD_ON) || (SIG_CELL))
			FSM_TEST_LOGIC ("Cell_Arrival")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "LK_TRAF && VSVD_ON && !SIG_CELL", "", "Cell_Arrival", "VD/D", "tr_43", "ams_atm_sw_v3 [Cell_Arrival -> VD/D : LK_TRAF && VSVD_ON && !SIG_CELL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "APP_TRAFFIC && !SIG_CELL", "", "Cell_Arrival", "Source_R1", "tr_45", "ams_atm_sw_v3 [Cell_Arrival -> Source_R1 : APP_TRAFFIC && !SIG_CELL / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "(LK_TRAF && !VSVD_ON) || (SIG_CELL)", "", "Cell_Arrival", "Fabric Delay", "tr_47", "ams_atm_sw_v3 [Cell_Arrival -> Fabric Delay : (LK_TRAF && !VSVD_ON) || (SIG_CELL) / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Cloud) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "Cloud", state9_enter_exec, "ams_atm_sw_v3 [Cloud enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Cloud enter execs]", state9_enter_exec)
				{
				/*********************************************************/
				/** This event indicates that a cell has arrived		**/
				/** either from the ATM layer or the ATM translation	**/
				/** module. Information about the cell is obtained		**/
				/** from the cell header								**/
				/*********************************************************/
				
				/* Obtain the incoming cell and extract input and output */
				/* port information 									 */
				atm_cell_pkptr = ams_atm_sw_cell_arrival_handle (intrpt_strm, intrpt_type);
				
				if (record_atm_vc_shandle == OPC_TRUE)
					{
					/* This node is a source of a connection	*/
					/* The ATM VC Statustics need to be 		*/
					/* recorded on this node.					*/
					ams_atm_vc_load_stat_write (atm_state_ptr, layer_module_id, do_bgutil, 
						call_dsptr, atm_cell_pkptr, atm_connection_handle, port_value);
					}
				
				/* Obtain the output stream index for the output port's transmitter	*/
				if (!(atm_state_ptr->port_data.port_array [port_value].logical_port))
					{
					/* Regular physical port. */
					stream_index = atm_state_ptr->port_data.port_array [port_value].sw_out_stream_index [0];
					}
				else
					{
					/* Logical port. */
					stream_index = ams_atm_ima_outstrm_get (&atm_state_ptr->port_data.port_array [port_value], OPC_NIL);
					}
				
				if (SIG_CELL)
					{
					/* This is an ATM signaling cell. The current cloud implementation assumes	*/
					/* no signaling cell losses.												*/ 
					if (!sim_efficiency)
						{
						/* Send the cell to the transmitter			*/
						op_pk_send (atm_cell_pkptr, stream_index);
						}
					else
						{
						/* Transmit the cell in the efficient mode	*/
						ams_atm_sw_transmit_cell_efficient (atm_cell_pkptr, 0.0);
						}
					}
				else
					{
				
					/* Update Statistics for Traffic received */
					op_stat_write (cloud_cells_rcvd_shandle, 1.0);
					op_stat_write (cloud_cells_rcvd_shandle, 0.0);
					op_stat_write (cloud_bits_rcvd_shandle,  424.0);
					op_stat_write (cloud_bits_rcvd_shandle,  0.0);
				
					/* Determine if this data cell needs to be discarded.	*/
				    if (op_dist_uniform (1.0) < cell_loss_ratio)
				    	{   
					    op_pk_destroy (atm_cell_pkptr);
				
						/* Update the Cells Dropped Statistics */
						op_stat_write (cloud_cells_dropped_shandle, 1.0);
						op_stat_write (cloud_cells_dropped_shandle, 0.0);
						}	
					else
						{
						/* Compute the Transmission delay for this cell */
						tx_delay =  atm_state_ptr->port_data.port_array [port_value].cell_tx_delay;
				
						/* Compute the Latency that this cell will incur */
						latency = ams_atm_sw_cloud_latency_determine (tx_delay, atm_cell_pkptr);
						
						if (!sim_efficiency)
							{
							/* Send the cell to the transmitter			*/
							op_pk_send_delayed (atm_cell_pkptr, stream_index, latency);
							}
						else
							{
							/* Transmit the cell in the efficient mode	*/
							ams_atm_sw_transmit_cell_efficient (atm_cell_pkptr, latency);
							}
				
						/* Update the Traffic Forwarded Statistics */	
						op_stat_write (cloud_cells_fwd_shandle, 1.0);
						op_stat_write (cloud_cells_fwd_shandle, 0.0);
						op_stat_write (cloud_bits_fwd_shandle,  424.0);
						op_stat_write (cloud_bits_fwd_shandle,  0.0);
						}
					}
				   
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"ams_atm_sw_v3")


			/** state (Cloud) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "Cloud", "ams_atm_sw_v3 [Cloud exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Cloud exit execs]", state9_exit_exec)
				{
				/* Obtain the Interrupt Related Information */
				
				/* Determine the interrupt type */
				intrpt_type 	= op_intrpt_type ();
				
				/* If it is a stream interrupt, obtain the stream index */ 
				if (intrpt_type == OPC_INTRPT_STRM)
					intrpt_strm  = op_intrpt_strm ();
				else
					intrpt_code = op_intrpt_code ();
				
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (Cloud) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_sw_v3 [Cloud trans conditions]", state9_trans_conds)
			FSM_INIT_COND (ENDSIM || EVENT_STORED)
			FSM_TEST_COND (CELL_ARRIVAL)
			FSM_TEST_LOGIC ("Cloud")
			FSM_PROFILE_SECTION_OUT (state9_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ENDSIM || EVENT_STORED", "", "Cloud", "Wait", "tr_415", "ams_atm_sw_v3 [Cloud -> Wait : ENDSIM || EVENT_STORED / ]")
				FSM_CASE_TRANSIT (1, 9, state9_enter_exec, ;, "CELL_ARRIVAL", "", "Cloud", "Cloud", "tr_417", "ams_atm_sw_v3 [Cloud -> Cloud : CELL_ARRIVAL / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_sw_v3")
		}
	}




void
_op_ams_atm_sw_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_sw_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Display connection information			*/
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* String to store the object ID		*/
			/* for diagnostic purposes				*/
			char						objid_string [256];
			
			/* Print information.					*/
			ams_neighbor_data_print (nbr_data_ptr, ams_neighbor_desc_print_noop);
		
			/* Print neighbor information.			*/
			ams_objid_convert (tlx_module_id, objid_string);
			printf ("ATM Translation module object ID: %s\n", objid_string);
			ams_objid_convert (layer_module_id, objid_string);
			printf ("ATM Layer module object ID: %s\n\n", objid_string);	
			}	
		
		/* General switch information				*/
		if (LTRACE_GEN_ACTIVE)
			{
			printf ("************************************\n");
			printf ("**** Switch General Information ****\n");
			printf ("************************************\n");
			printf ("Fabric delay %f\n", fabric_delay);
			if (vsvd_mode)
				{
				if (feedback_scheme == AMSC_ATM_FEEDBACK_ERICA)
					printf ("ABR Feedback Scheme ERICA, VSVD ON");
				else if (feedback_scheme == AMSC_ATM_FEEDBACK_EFCI)
					printf ("ABR Feedback Scheme EFCI, VSVD ON");
				}
			else
				{
				if (feedback_scheme == AMSC_ATM_FEEDBACK_ERICA)
					printf ("ABR Feedback Scheme ERICA, VSVD OFF");
				else if (feedback_scheme == AMSC_ATM_FEEDBACK_EFCI)
					printf ("ABR Feedback Scheme EFCI, VSVD OFF");
				}
			}
		
		/* For ABR calls, print the ABR parameters	*/
		if (LTRACE_ABR_ACTIVE)
			{
			if (call_dsptr != OPC_NIL)
				{
				printf ("**************************\n");
				printf ("**** Traffic Contract ****\n");
				printf ("**************************\n");
				ams_traffic_contract_print (call_dsptr->traf_contract_ptr);
				printf ("\n");
		
				printf ("************************\n");
				printf ("**** ABR Parameters ****\n");
				printf ("************************\n");
				ams_tm_abr_parms_print (vc_ptr);	
				}
			}
		
		/* Print the ATM state information			*/
		if (LTRACE_ACTIVE)
			{
			ams_atm_state_print (atm_state_ptr);
			}
		
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_atm_sw_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_sw_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_sw_v3_svar function. */
#undef pid_string
#undef my_id
#undef nbr_data_ptr
#undef stored_event_list
#undef stored_event_pending
#undef layer_module_id
#undef tlx_module_id
#undef from_layer_stream_index
#undef from_tlx_stream_index
#undef atm_state_ptr
#undef debug_mode
#undef fabric_delay
#undef evh
#undef pkt_list
#undef vsvd_mode
#undef feedback_scheme
#undef acr_handle
#undef acr_stat_reg_status
#undef vpi_value
#undef vci_value
#undef port_value
#undef pt_index
#undef pdesc_ptr
#undef vp_ptr
#undef vc_ptr
#undef input_pdesc_ptr
#undef input_vp_ptr
#undef input_vc_ptr
#undef call_dsptr
#undef rm_cell_flag
#undef cell_count
#undef input_port
#undef input_vpi
#undef input_vci
#undef sim_efficiency
#undef tr_info
#undef debug_string
#undef direc
#undef ccr_new
#undef call_info_lptr
#undef queue_info_lptr
#undef log_written
#undef curr_sim_time
#undef acr_log_written
#undef port_last_txn_end_time
#undef cell_loss_ratio
#undef cell_latency_dhandle
#undef atm_cloud_flag
#undef clp_value
#undef call_ref_in_pkt
#undef record_atm_vc_shandle
#undef atm_connection_handle
#undef queue_info_ptr
#undef apply_ABR_rules
#undef cloud_cell_latency_shandle
#undef cloud_cells_fwd_shandle
#undef cloud_bits_fwd_shandle
#undef cloud_cells_rcvd_shandle
#undef cloud_bits_rcvd_shandle
#undef cloud_cells_dropped_shandle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_sw_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_sw_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_sw_v3)",
		sizeof (ams_atm_sw_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_sw_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_sw_v3_state * ptr;
	FIN_MT (_op_ams_atm_sw_v3_alloc (obtype))

	ptr = (ams_atm_sw_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_sw_v3 [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_sw_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_sw_v3_state		*prs_ptr;

	FIN_MT (_op_ams_atm_sw_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_sw_v3_state *)gen_ptr;

	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
		FOUT
		}
	if (strcmp ("stored_event_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_list);
		FOUT
		}
	if (strcmp ("stored_event_pending" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_pending);
		FOUT
		}
	if (strcmp ("layer_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->layer_module_id);
		FOUT
		}
	if (strcmp ("tlx_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tlx_module_id);
		FOUT
		}
	if (strcmp ("from_layer_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_layer_stream_index);
		FOUT
		}
	if (strcmp ("from_tlx_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_tlx_stream_index);
		FOUT
		}
	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("fabric_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->fabric_delay);
		FOUT
		}
	if (strcmp ("evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->evh);
		FOUT
		}
	if (strcmp ("pkt_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkt_list);
		FOUT
		}
	if (strcmp ("vsvd_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vsvd_mode);
		FOUT
		}
	if (strcmp ("feedback_scheme" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->feedback_scheme);
		FOUT
		}
	if (strcmp ("acr_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->acr_handle);
		FOUT
		}
	if (strcmp ("acr_stat_reg_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->acr_stat_reg_status);
		FOUT
		}
	if (strcmp ("vpi_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vpi_value);
		FOUT
		}
	if (strcmp ("vci_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vci_value);
		FOUT
		}
	if (strcmp ("port_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->port_value);
		FOUT
		}
	if (strcmp ("pt_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pt_index);
		FOUT
		}
	if (strcmp ("pdesc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pdesc_ptr);
		FOUT
		}
	if (strcmp ("vp_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vp_ptr);
		FOUT
		}
	if (strcmp ("vc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vc_ptr);
		FOUT
		}
	if (strcmp ("input_pdesc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_pdesc_ptr);
		FOUT
		}
	if (strcmp ("input_vp_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_vp_ptr);
		FOUT
		}
	if (strcmp ("input_vc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_vc_ptr);
		FOUT
		}
	if (strcmp ("call_dsptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_dsptr);
		FOUT
		}
	if (strcmp ("rm_cell_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rm_cell_flag);
		FOUT
		}
	if (strcmp ("cell_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cell_count);
		FOUT
		}
	if (strcmp ("input_port" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_port);
		FOUT
		}
	if (strcmp ("input_vpi" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_vpi);
		FOUT
		}
	if (strcmp ("input_vci" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_vci);
		FOUT
		}
	if (strcmp ("sim_efficiency" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sim_efficiency);
		FOUT
		}
	if (strcmp ("tr_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_info);
		FOUT
		}
	if (strcmp ("debug_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->debug_string);
		FOUT
		}
	if (strcmp ("direc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->direc);
		FOUT
		}
	if (strcmp ("ccr_new" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ccr_new);
		FOUT
		}
	if (strcmp ("call_info_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_info_lptr);
		FOUT
		}
	if (strcmp ("queue_info_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->queue_info_lptr);
		FOUT
		}
	if (strcmp ("log_written" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->log_written);
		FOUT
		}
	if (strcmp ("curr_sim_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->curr_sim_time);
		FOUT
		}
	if (strcmp ("acr_log_written" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->acr_log_written);
		FOUT
		}
	if (strcmp ("port_last_txn_end_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->port_last_txn_end_time);
		FOUT
		}
	if (strcmp ("cell_loss_ratio" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cell_loss_ratio);
		FOUT
		}
	if (strcmp ("cell_latency_dhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cell_latency_dhandle);
		FOUT
		}
	if (strcmp ("atm_cloud_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_cloud_flag);
		FOUT
		}
	if (strcmp ("clp_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->clp_value);
		FOUT
		}
	if (strcmp ("call_ref_in_pkt" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_ref_in_pkt);
		FOUT
		}
	if (strcmp ("record_atm_vc_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->record_atm_vc_shandle);
		FOUT
		}
	if (strcmp ("atm_connection_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_connection_handle);
		FOUT
		}
	if (strcmp ("queue_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->queue_info_ptr);
		FOUT
		}
	if (strcmp ("apply_ABR_rules" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->apply_ABR_rules);
		FOUT
		}
	if (strcmp ("cloud_cell_latency_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cloud_cell_latency_shandle);
		FOUT
		}
	if (strcmp ("cloud_cells_fwd_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cloud_cells_fwd_shandle);
		FOUT
		}
	if (strcmp ("cloud_bits_fwd_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cloud_bits_fwd_shandle);
		FOUT
		}
	if (strcmp ("cloud_cells_rcvd_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cloud_cells_rcvd_shandle);
		FOUT
		}
	if (strcmp ("cloud_bits_rcvd_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cloud_bits_rcvd_shandle);
		FOUT
		}
	if (strcmp ("cloud_cells_dropped_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cloud_cells_dropped_shandle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

