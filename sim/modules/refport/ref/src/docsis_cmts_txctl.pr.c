/* PROVENANCE: the reference's own process model docsis/docsis_cmts_txctl.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m docsis_cmts_txctl -mod_dirs C:\Users\Docker\nlgen_pr
 * (25811 bytes, 721 lines as generated; sha256 417b0d024694c8fea7eebeecda4903100060f402ff257d279249121defe4610a).
 * The installation ships this model as a .pr.m only. Manifest row: model `docsis_cmts_txctl` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: docsis_cmts_txctl.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char docsis_cmts_txctl_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A73 6B2B1A73 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include Files.  */
#include <string.h>
#include <docsis.h>
#include <docsis_frame.h>
#include <docsis_constants.h>
#include <docsis_support.h>

/* Define macros.                                         */
#define	ARRIVAL		(invoker_mode == OPC_PROINV_INDIRECT)
#define	END_TX		(invoker_mode == OPC_PROINV_DIRECT) &&  (intrpt_type == OPC_INTRPT_SELF)
#define	START_TX	start_transmission == OPC_TRUE
#define	WAIT		start_transmission == OPC_FALSE

/**description**/
typedef struct 
	{		
	List*	lst_data_pkts;		/* List (FIFO) for the Data packets. 		*/		
	List*	lst_mgmnt_pkts;		/* List (FIFO) for the Management packets. 	*/	
	double	last_send_time;		/* The last time a frame was completely		*/
								/* sent on this downstream.					*/	
	} DocsisT_Dnstrm_Tx_State;

/* Function prototypes.	*/
static void			docsis_conn_bus_stat_reg (void);
static void			docsis_conn_bus_stat_write (int channel_id, OpT_Packet_Size pkt_size, double send_out_time);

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
	Prohandle	              		proc_prohandle                                  ;	/* Process handle for this process. */
	Objid	                  		mod_objid                                       ;	/* Object ID of the surronding module. */
	int	                    		num_dnstrm_channels                             ;	/* Number of downstream channels */
	DocsisT_Dnstrm_Ch_Sv*	  		dnstrm_ch_sv_arr                                ;	/* Pointer to an array of structures where each structure holds */
	                        		                                                	/* information about the state variables related to a 			       */
	                        		                                                	/* downstream channel.							                                   */
	DocsisT_Dnstrm_Tx_State*			dnstrm_ch_tx_state_arr                          ;	/* Pointer to an array of structures where each structure holds */
	                        		                                                	/* information about queue state for a downstream channel.		    */
	Objid	                  		bus_objid                                       ;	/* Object ID of the connected bus.		 */
	Stathandle	             		bus_thruput_bps_stathandle                      ;	/* Statistic handle to  statistic on the connected bus.	 */
	Stathandle	             		bus_thruput_pps_stathandle                      ;	/* Statistic handle to  statistic on the connected bus.	 */
	DocsisT_Bus_Channel_Stathandle*			channel_stathandle                              ;
	} docsis_cmts_txctl_state;

#define proc_prohandle          		op_sv_ptr->proc_prohandle
#define mod_objid               		op_sv_ptr->mod_objid
#define num_dnstrm_channels     		op_sv_ptr->num_dnstrm_channels
#define dnstrm_ch_sv_arr        		op_sv_ptr->dnstrm_ch_sv_arr
#define dnstrm_ch_tx_state_arr  		op_sv_ptr->dnstrm_ch_tx_state_arr
#define bus_objid               		op_sv_ptr->bus_objid
#define bus_thruput_bps_stathandle		op_sv_ptr->bus_thruput_bps_stathandle
#define bus_thruput_pps_stathandle		op_sv_ptr->bus_thruput_pps_stathandle
#define channel_stathandle      		op_sv_ptr->channel_stathandle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	docsis_cmts_txctl_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((docsis_cmts_txctl_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
docsis_conn_bus_stat_reg (void)
	{
	int				i;	
	
	/** Register Downstream DOCSIS statistics.	**/
	FIN (docsis_conn_bus_stat_reg ());
	
	bus_thruput_bps_stathandle 	= op_stat_obj_reg ("DOCSIS.Downstream Bus Throughput (bits/sec)", bus_objid, OPC_STAT_INDEX_NONE);
	
	bus_thruput_pps_stathandle 	= op_stat_obj_reg ("DOCSIS.Downstream Bus Throughput (pkts/sec)", bus_objid,  OPC_STAT_INDEX_NONE);
	
	channel_stathandle = (DocsisT_Bus_Channel_Stathandle*) op_prg_mem_alloc 
															(sizeof (DocsisT_Bus_Channel_Stathandle) * DOCSISC_MAX_DOWNSTRM_CH);
		
	for (i = 0; i < DOCSISC_MAX_DOWNSTRM_CH; i++)
		{		
		channel_stathandle [i].thruput_bps_stathandle = op_stat_obj_reg ("DOCSIS.Downstream Channel Throughput (bits/sec)", bus_objid, i);
			
		channel_stathandle [i].thruput_pps_stathandle = op_stat_obj_reg ("DOCSIS.Downstream Channel Throughput (pkts/sec)", bus_objid, i);
		}
			
	FOUT;
	}


static void
docsis_conn_bus_stat_write (int channel_id, OpT_Packet_Size pkt_size, double send_out_time)
	{
	
	/** Writes downstream channel and bus statistics.	**/
	FIN (docsis_conn_bus_stat_write (channel_idpkptr, sent_out_time));
	
	op_stat_write_t (bus_thruput_bps_stathandle, pkt_size, send_out_time);
	
	op_stat_write_t (bus_thruput_pps_stathandle, 1.0, send_out_time);
	
	op_stat_write_t (bus_thruput_pps_stathandle, 0.0, send_out_time);
	
	/* Write the channel statistics.	*/
	op_stat_write_t (channel_stathandle [channel_id].thruput_bps_stathandle, pkt_size, send_out_time);
	
	op_stat_write_t (channel_stathandle [channel_id].thruput_pps_stathandle, 1.0, send_out_time);
	
	op_stat_write_t (channel_stathandle [channel_id].thruput_pps_stathandle, 0.0, send_out_time);
	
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
	void docsis_cmts_txctl (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_docsis_cmts_txctl_init (int * init_block_ptr);
	void _op_docsis_cmts_txctl_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_docsis_cmts_txctl_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_docsis_cmts_txctl_alloc (VosT_Obtype, int);
	void _op_docsis_cmts_txctl_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
docsis_cmts_txctl (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (docsis_cmts_txctl ());

		{
		/* Temporary Variables */
		/* Mode of the invoker.                                  */
		int						invoker_mode;
		
		/* Interrupt type.                                       */
		int						intrpt_type;
		
		/* Transition.                                           */
		Boolean					start_transmission;
		
		/* Packets.                                              */
		Packet*					frame_pkptr;
		
		/* MAC header.	*/
		DocsisT_MAC_Header*		mac_hdr_ptr;
		
		int*					num_dnstrm_ptr;
		
		DocsisT_Channel_Info* 	channel_info_ptr;
		
		double					tx_time;
		
		int						dnstrm_id;
		
		int 					i;
		
		double					interleave_delay;
		
		Ici*					iciptr;
		
		OpT_Packet_Size 		pkt_size;
		/* End of Temporary Variables */


		FSM_ENTER ("docsis_cmts_txctl")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "Init", "docsis_cmts_txctl [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [Init enter execs]", state0_enter_exec)
				{
				/*********************************************************/
				/**														**/
				/** This state is invoked to perform initialization. 	**/
				/**														**/
				/*********************************************************/
				
				/* Obtain the process handle and module object ID.      */
				proc_prohandle 	= op_pro_self ();
				mod_objid 		= op_id_self ();
				
				/* Register statistic wires for be delivered to this     */
				/* child proces rather than delivered to the root        */
				/* process.                                              */
				op_intrpt_type_register (OPC_INTRPT_STAT, proc_prohandle);
				
				/* Get a handle to the shared memory block */
				dnstrm_ch_sv_arr = (DocsisT_Dnstrm_Ch_Sv *) op_pro_parmem_access ();
				
				/* Get the number of downstreams being used */
				num_dnstrm_ptr = (int *) op_pro_argmem_access ();
				num_dnstrm_channels = *num_dnstrm_ptr;
				
				/* Create an array of structures to hold the queue and tx */
				/* state for each downstream channel defined by the user  */
				dnstrm_ch_tx_state_arr = (DocsisT_Dnstrm_Tx_State *) op_prg_mem_alloc (sizeof (DocsisT_Dnstrm_Tx_State) * num_dnstrm_channels);
				
				if (!dnstrm_ch_tx_state_arr)
					{
					 op_sim_end ("Memory allocation failure in the DOCSIS CMTS_TXCTL process.", "Unable to allocate memory.", OPC_NIL, OPC_NIL);
					}
				
				
				/* Create a pair of lists for each downstream channel.		*/
				/* One list for the Management packets and the other for	*/
				/* the Data packets. Also initialize the last_send_time		*/
				/* for each downstream.										*/
				for (i = 0; i < num_dnstrm_channels; i++)
					{
					dnstrm_ch_tx_state_arr[i].lst_mgmnt_pkts 	 = op_prg_list_create ();
					dnstrm_ch_tx_state_arr[i].lst_data_pkts		 = op_prg_list_create ();
					dnstrm_ch_tx_state_arr[i].last_send_time	 = 0;
					}
				
				/* Get the object ID of the connected bus.	*/
				bus_objid = docsis_support_conn_bus_objid_get (mod_objid);
				
				/* Register Bus statistics.	*/
				docsis_conn_bus_stat_reg ();
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (Init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "Init", "docsis_cmts_txctl [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Init", "Wait", "tr_0", "docsis_cmts_txctl [Init -> Wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Wait", state1_enter_exec, "docsis_cmts_txctl [Wait enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [Wait enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"docsis_cmts_txctl")


			/** state (Wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Wait", "docsis_cmts_txctl [Wait exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [Wait exit execs]", state1_exit_exec)
				{
				/** Determine the type of interrupt and the transition to make.   **/
				
				op_pro_invoker (proc_prohandle, &invoker_mode);
				
				if (invoker_mode == OPC_PROINV_DIRECT)
					{
					/** Process model has been directly invoked via an    **/
					/** interrupt delivered by the kernel.                **/
				
					/* Obtain the type of interrupt.                     */
					intrpt_type = op_intrpt_type ();
					
					/* Obtain the downstream channel ID */
					dnstrm_id = op_intrpt_code ();
					}
				else
					{
					/** Received a frame from the calling process **/
					
					/* Obtain the frame from the calling process.*/
					frame_pkptr = (Packet*) op_pro_argmem_access ();
					
					/* Get the downstream channel ID associated with the interrupt from the ICI	 */
					iciptr = op_pk_ici_get (frame_pkptr);
					op_ici_attr_get (iciptr, "channel_id", &dnstrm_id);
					
					op_ici_destroy (iciptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (Wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [Wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (ARRIVAL)
			FSM_TEST_COND (END_TX)
			FSM_TEST_LOGIC ("Wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "ARRIVAL", "", "Wait", "Arrival", "tr_2", "docsis_cmts_txctl [Wait -> Arrival : ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "END_TX", "", "Wait", "End Tx", "tr_11", "docsis_cmts_txctl [Wait -> End Tx : END_TX / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "Arrival", state2_enter_exec, "docsis_cmts_txctl [Arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [Arrival enter execs]", state2_enter_exec)
				{
				/*********************************************************/
				/**														**/
				/** This state is entered when a frame from a higher 	**/
				/** layer is to be sent. The downstream channel on 		**/
				/**	which the frame needs to be sent is identified 		**/
				/** before entering this state. This downstream channel **/
				/** id is used to access the appropriate FIFO lists to	**/
				/** enque the frame.									**/
				/**														**/
				/** Depending on a frame type, the frame is inserted 	**/
				/** into												**/
				/** - a list for data traffic, or						**/
				/** - a list for management traffic.					**/
				/** If there is no transmission going on, the frame		**/
				/** is immediately transmitted.							**/
				/**														**/
				/*********************************************************/
				
				
				/* Determine whether transmission can take place		*/
				/* immediately or not.									*/
				if (op_sim_time () >= dnstrm_ch_tx_state_arr[dnstrm_id].last_send_time)
					{
					/** Transmission can start.	**/
					start_transmission = OPC_TRUE;
					}
				else
					{
					/** Transmission should be deferred.	**/
					start_transmission = OPC_FALSE;
					}
				
				/* Access information to determine what queue to insert	*/
				/* the frame.											*/
				op_pk_nfd_access (frame_pkptr, "MAC Header", &mac_hdr_ptr);
				
				/* Enqueue the packet appropriately.					*/
				if (mac_hdr_ptr->fc_param == DocsisC_Frame_Cntrl_Parm_Data)
					{
					/** This is a data frame.	**/
					
					/* Enqueue the frame into the data list.	*/
					op_prg_list_insert (dnstrm_ch_tx_state_arr[dnstrm_id].lst_data_pkts, frame_pkptr, OPC_LISTPOS_TAIL);
					}
				else
					{
					/** This is a management queue.	**/
					
					/* Enqueue the frame into the management list.	*/
					op_prg_list_insert (dnstrm_ch_tx_state_arr[dnstrm_id].lst_mgmnt_pkts, frame_pkptr, OPC_LISTPOS_TAIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (Arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "Arrival", "docsis_cmts_txctl [Arrival exit execs]")


			/** state (Arrival) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [Arrival trans conditions]", state2_trans_conds)
			FSM_INIT_COND (WAIT)
			FSM_TEST_COND (START_TX)
			FSM_TEST_LOGIC ("Arrival")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "WAIT", "", "Arrival", "Wait", "tr_4", "docsis_cmts_txctl [Arrival -> Wait : WAIT / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "START_TX", "", "Arrival", "Start Tx", "tr_6", "docsis_cmts_txctl [Arrival -> Start Tx : START_TX / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Start Tx) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "Start Tx", state3_enter_exec, "docsis_cmts_txctl [Start Tx enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [Start Tx enter execs]", state3_enter_exec)
				{
				/*********************************************************/
				/**														**/
				/** This state is entered when a frame is to be 		**/
				/** transmitted.										**/
				/** Frames from management queue are always transmitted **/
				/** first (the management queue has a higher priority)	**/
				/**														**/
				/*********************************************************/
				
				
				/* A frame needs to be transmitted.  Determine what      */
				/* frame to transmit and transmit it.                    */
				if (op_prg_list_size (dnstrm_ch_tx_state_arr[dnstrm_id].lst_mgmnt_pkts) > 0)
					{
					/** This is a management frame.	**/
					
					/* Remove the data from queue.	*/
					frame_pkptr = (Packet *) op_prg_list_remove (dnstrm_ch_tx_state_arr[dnstrm_id].lst_mgmnt_pkts, OPC_LISTPOS_HEAD);
					
					pkt_size = op_pk_total_size_get (frame_pkptr);
					
					tx_time = (double) (pkt_size)/(dnstrm_ch_sv_arr[dnstrm_id].dnstrm_data_rate);
					
					dnstrm_ch_tx_state_arr[dnstrm_id].last_send_time = op_sim_time () + tx_time;
					
					/* The Management packets are sent without any interleave latency */
					interleave_delay = 0.0;
					}
				else
					{
					/** This is a data frame.	**/
					
					/* Remove the data from queue.	*/
					frame_pkptr = (Packet *) op_prg_list_remove (dnstrm_ch_tx_state_arr[dnstrm_id].lst_data_pkts, OPC_LISTPOS_HEAD);
					
					pkt_size = op_pk_total_size_get (frame_pkptr);
					
					tx_time = (double) (pkt_size)/(dnstrm_ch_sv_arr[dnstrm_id].dnstrm_data_rate);
					
					dnstrm_ch_tx_state_arr[dnstrm_id].last_send_time = op_sim_time () + tx_time;
					
					interleave_delay = dnstrm_ch_sv_arr[dnstrm_id].dnstrm_latency;
					}
				
				/* Set the "Channel Info" field of the frame.	*/
				/* This field is not a part of a DOCSIS frame, but it is used	*/
				/* for simulation purposes. The values set here are accessed by	*/
				/* docsis pipeline stages.										*/
				channel_info_ptr = (DocsisT_Channel_Info*) op_prg_mem_alloc (sizeof (DocsisT_Channel_Info));
				
				channel_info_ptr->tx_freq 		= dnstrm_ch_sv_arr[dnstrm_id].dnstrm_cen_freq;
				channel_info_ptr->tx_bw  		= dnstrm_ch_sv_arr[dnstrm_id].dnstrm_bw;
				channel_info_ptr->tx_data_rate 	= dnstrm_ch_sv_arr[dnstrm_id].dnstrm_data_rate;
							
				op_pk_nfd_set_ptr (frame_pkptr, "Channel Info", channel_info_ptr, 
								op_prg_mem_copy_create, op_prg_mem_free, sizeof (DocsisT_Channel_Info));
				
				/* Schedule an interrupt to send the next frame.	*/
				/* Use the dnstrm_id as the interrupt code so that 	*/
				/* when a transition occurs to END TX state, it 	*/
				/* would know which list pair to use.				*/
				op_intrpt_schedule_self (dnstrm_ch_tx_state_arr[dnstrm_id].last_send_time, dnstrm_id);
				
				/* Transmit the frame.                                   */
				op_pk_send_delayed (frame_pkptr, dnstrm_id, interleave_delay);
				
				/* Write the statistics.	*/
				docsis_conn_bus_stat_write (dnstrm_id, pkt_size, op_sim_time () + interleave_delay);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (Start Tx) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "Start Tx", "docsis_cmts_txctl [Start Tx exit execs]")


			/** state (Start Tx) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Start Tx", "Wait", "tr_10", "docsis_cmts_txctl [Start Tx -> Wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (End Tx) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "End Tx", state4_enter_exec, "docsis_cmts_txctl [End Tx enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [End Tx enter execs]", state4_enter_exec)
				{
				/*********************************************************/
				/**														**/
				/** This state is entered when a transmission has been	**/
				/** completed. 											**/
				/** If there is another frame in the queue, the process	**/
				/** transfers to Start TX state and its transmission 	**/
				/** starts.												**/
				/**														**/
				/*********************************************************/
				
				/* Determine if another transmission should take place.  */
				if ((op_prg_list_size (dnstrm_ch_tx_state_arr[dnstrm_id].lst_mgmnt_pkts) > 0) ||
						(op_prg_list_size (dnstrm_ch_tx_state_arr[dnstrm_id].lst_data_pkts) > 0))
					start_transmission = OPC_TRUE;
				else
					start_transmission = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (End Tx) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "End Tx", "docsis_cmts_txctl [End Tx exit execs]")


			/** state (End Tx) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts_txctl [End Tx trans conditions]", state4_trans_conds)
			FSM_INIT_COND (START_TX)
			FSM_TEST_COND (WAIT)
			FSM_TEST_LOGIC ("End Tx")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "START_TX", "", "End Tx", "Start Tx", "tr_8", "docsis_cmts_txctl [End Tx -> Start Tx : START_TX / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "WAIT", "", "End Tx", "Wait", "tr_13", "docsis_cmts_txctl [End Tx -> Wait : WAIT / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"docsis_cmts_txctl")
		}
	}




void
_op_docsis_cmts_txctl_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_docsis_cmts_txctl_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_docsis_cmts_txctl_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_docsis_cmts_txctl_svar function. */
#undef proc_prohandle
#undef mod_objid
#undef num_dnstrm_channels
#undef dnstrm_ch_sv_arr
#undef dnstrm_ch_tx_state_arr
#undef bus_objid
#undef bus_thruput_bps_stathandle
#undef bus_thruput_pps_stathandle
#undef channel_stathandle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_docsis_cmts_txctl_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_docsis_cmts_txctl_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (docsis_cmts_txctl)",
		sizeof (docsis_cmts_txctl_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_docsis_cmts_txctl_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	docsis_cmts_txctl_state * ptr;
	FIN_MT (_op_docsis_cmts_txctl_alloc (obtype))

	ptr = (docsis_cmts_txctl_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "docsis_cmts_txctl [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_docsis_cmts_txctl_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	docsis_cmts_txctl_state		*prs_ptr;

	FIN_MT (_op_docsis_cmts_txctl_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (docsis_cmts_txctl_state *)gen_ptr;

	if (strcmp ("proc_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->proc_prohandle);
		FOUT
		}
	if (strcmp ("mod_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mod_objid);
		FOUT
		}
	if (strcmp ("num_dnstrm_channels" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_dnstrm_channels);
		FOUT
		}
	if (strcmp ("dnstrm_ch_sv_arr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dnstrm_ch_sv_arr);
		FOUT
		}
	if (strcmp ("dnstrm_ch_tx_state_arr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dnstrm_ch_tx_state_arr);
		FOUT
		}
	if (strcmp ("bus_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bus_objid);
		FOUT
		}
	if (strcmp ("bus_thruput_bps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bus_thruput_bps_stathandle);
		FOUT
		}
	if (strcmp ("bus_thruput_pps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bus_thruput_pps_stathandle);
		FOUT
		}
	if (strcmp ("channel_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->channel_stathandle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

