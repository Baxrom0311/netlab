/* PROVENANCE: the reference's own process model traf_gen/rpg_flow.pr.m, OPNET Modeler 14.5
 * standard model library, turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m rpg_flow -mod_dirs C:\Users\Docker\nlgen_pr
 * (32915 bytes, 842 lines as generated; sha256 792cd315e8eb2edb3e85d3a2d4795a256ac2571c69f4c2b8c79ab6a917a7f568).
 * The installation ships this model as a .pr.m only. Manifest row: model `rpg_flow` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: rpg_flow.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char rpg_flow_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA4A 6B2AFA4A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include files.					*/
#include	"oms_dist_support.h"
#include	"rpg.h"

/* Global variables.				*/

/* Flag to assure that simulation attributes are read	*/
/* only once.											*/
Boolean		rpg_flow_sim_attrs_read = OPC_FALSE;

/* Flag indicating whether flow information recoding	*/
/* feature is enabled.									*/
Boolean		rpg_flow_info_file = OPC_FALSE;

/* Common file pointer for flow information recording.	*/
FILE*		rpg_flow_file_ptr = OPC_NIL;

/* Input-output stream definitions.	*/
#define		RPGC_LOWER_LAYER_OUTSTRM		0

/* Interrupt code constants.		*/
#define		RPGC_PACKET_GENERATE			-1
#define		RPGC_FLOW_END					0

/* State transition definitions.	*/
#define		PACKET_GENERATE		((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == RPGC_PACKET_GENERATE))
#define		FLOW_END			((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == RPGC_FLOW_END) && !extended_flow)

/* State transition executive		*/
/* definitions.						*/
#define		FLOW_START			rpg_flow_start ();

/* Function prototypes.				*/
static void				rpg_flow_start (void);
static unsigned int		rpg_flow_dest_addr_determine (void);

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
	int	                    		index                                           ;	/* Unique identification number assigned to this  */
	                        		                                                	/* process by its parent.                         */
	RpgT_Process_State*	    		process_state_ptr                               ;	/* Handle to the information provided by the parent  */
	                        		                                                	/* at first invocation.                              */
	Evhandle	               		next_pk_evh                                     ;	/* Handle to the event scheduled to generate the  */
	                        		                                                	/* next packet of the ON period.                  */
	double	                 		mean_pk_arrival                                 ;	/* Mean packet generation rate for flows.  */
	Stathandle	             		flow_duration_hndl                              ;	/* Statictic for the flow durations.  */
	Stathandle	             		flow_packet_count_hndl                          ;	/* Statistic for the number of packets generated  */
	                        		                                                	/* within each flow.                              */
	Stathandle	             		filter_height_hndl                              ;	/* Statictic for packet generation rate (filter  */
	                        		                                                	/* height) of the flows.                         */
	Stathandle	             		one_pk_flow_hndl                                ;	/* Statictic for the count of flow that had only one  */
	                        		                                                	/* packet generated.                                  */
	int	                    		flow_packet_count                               ;	/* Total number of packets sent so far during the  */
	                        		                                                	/* current flow.                                   */
	double	                 		flow_bit_count                                  ;	/* Total number of bits of packets sent so far  */
	                        		                                                	/* during the current flow.                     */
	double	                 		time_last_packet_sent                           ;	/* Time when the last packet was sent.  */
	double	                 		time_next_packet_send                           ;	/* Time when the next packet will be sent.  */
	double	                 		flow_duration                                   ;	/* Duration of the current flow.  */
	double	                 		flow_end                                        ;	/* Ending time of current flow.  */
	unsigned int	           		dest_addr                                       ;	/* Destination of the generated packets, which may  */
	                        		                                                	/* be different for each flow.                      */
	OmsT_Dist_Handle	       		pk_size_dist_ptr                                ;	/* PDF for the sizes of packets generated by this  */
	                        		                                                	/* process model.                                  */
	RpgT_Destination_Array*			dest_recs_ptr                                   ;	/* Destination table used to select destinations for   */
	                        		                                                	/* the packets generated within each individual flow.  */
	RpgT_Operation_Mode	    		op_mode                                         ;	/* Flag indicating being running over a MAC module  */
	                        		                                                	/* or IP module.                                    */
	RpgT_Process_Type	      		pr_type                                         ;	/* Type of the arrival process being modeled by this  */
	                        		                                                	/* source.                                            */
	int	                    		outstrm                                         ;	/* Index of the stream to lower layer.  */
	Ici*	                   		pk_fwd_iciptr                                   ;	/* Handle to ICI to be associated with the generated  */
	                        		                                                	/* packets.                                           */
	RpgT_Sent_Stathandles*	 		sent_stats_hndl_ptr                             ;	/* Data structure that contains the local and global  */
	                        		                                                	/* statictic handles for the generated traffic.       */
	int	                    		tos                                             ;	/* Type of Service specification  */
	} rpg_flow_state;

#define index                   		op_sv_ptr->index
#define process_state_ptr       		op_sv_ptr->process_state_ptr
#define next_pk_evh             		op_sv_ptr->next_pk_evh
#define mean_pk_arrival         		op_sv_ptr->mean_pk_arrival
#define flow_duration_hndl      		op_sv_ptr->flow_duration_hndl
#define flow_packet_count_hndl  		op_sv_ptr->flow_packet_count_hndl
#define filter_height_hndl      		op_sv_ptr->filter_height_hndl
#define one_pk_flow_hndl        		op_sv_ptr->one_pk_flow_hndl
#define flow_packet_count       		op_sv_ptr->flow_packet_count
#define flow_bit_count          		op_sv_ptr->flow_bit_count
#define time_last_packet_sent   		op_sv_ptr->time_last_packet_sent
#define time_next_packet_send   		op_sv_ptr->time_next_packet_send
#define flow_duration           		op_sv_ptr->flow_duration
#define flow_end                		op_sv_ptr->flow_end
#define dest_addr               		op_sv_ptr->dest_addr
#define pk_size_dist_ptr        		op_sv_ptr->pk_size_dist_ptr
#define dest_recs_ptr           		op_sv_ptr->dest_recs_ptr
#define op_mode                 		op_sv_ptr->op_mode
#define pr_type                 		op_sv_ptr->pr_type
#define outstrm                 		op_sv_ptr->outstrm
#define pk_fwd_iciptr           		op_sv_ptr->pk_fwd_iciptr
#define sent_stats_hndl_ptr     		op_sv_ptr->sent_stats_hndl_ptr
#define tos                     		op_sv_ptr->tos

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	rpg_flow_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((rpg_flow_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
rpg_flow_start (void)
	{
	double		adjusted_filter_height;
	double		current_time;

	/** This function is called at the start of each flow. It initializes	**/
	/** the related variables and resets the flow statistics. It also sends	**/
	/** the first packet of the flow, which indicates its start. Following	**/
	/** that the packet generation rate is adjusted to compensate the		**/
	/** initial packet with zero interarrival time.							**/
	FIN (rpg_flow_start ());

	/* Store the current simulation time into a local variable.				*/
	current_time = op_sim_time ();
	
	/* Schedule the interrupt that will indicate the end of the flow.		*/
	flow_duration = oms_dist_outcome (process_state_ptr->flow_dur_dist_ptr);
	flow_end      = current_time + flow_duration;
	op_intrpt_schedule_self (flow_end, RPGC_FLOW_END);

	/* Load the mean packet arrival time that will be used while scheduling	*/
	/* packet arrivals.	 First adjust the filter height since we will		*/
	/* always generate a packet at the beginning of each flow.				*/
	adjusted_filter_height = process_state_ptr->filter_height - 1.0 / flow_duration;

	/* Reset the counts for the bits and packets that will be generated		*/
	/* within this flow.													*/
	flow_packet_count = 0;
	flow_bit_count    = 0.0;

	/* Using the distribution weights in the destination records array,		*/
	/* determine the destination of the packets that will be generated		*/
	/* durign this flow.													*/
	dest_addr = rpg_flow_dest_addr_determine ();

	/* We start each flow with a packet.									*/
	flow_bit_count += (double) rpg_pk_send (pk_size_dist_ptr, op_mode, dest_addr, pk_fwd_iciptr, outstrm, sent_stats_hndl_ptr, tos);
	time_last_packet_sent = current_time; 

	/* Update the packet counter.											*/
	flow_packet_count++;

	/* Schedule the generation of the next packet. If adjusted filter		*/
	/* height (i.e. packet arrival rate) is less than zero then that means	*/
	/* we will generate only one packet for this flow.						*/
	if (adjusted_filter_height > 0)
		{
		/* Load the mean packet arrival rate.								*/
		mean_pk_arrival = 1.0 / adjusted_filter_height;

		/* Schedule the creation of the flow's next packet.					*/
		time_next_packet_send = current_time + op_dist_exponential (mean_pk_arrival);
		next_pk_evh = op_intrpt_schedule_self (time_next_packet_send, RPGC_PACKET_GENERATE);
        }
	else
		/* Adjusted filter height, i.e. new packet generation rate is zero	*/
		/* or negative, which means we will not generate any more packets	*/
		/* within this flow. Record the flow as a one-packet-flow.			*/
		{
		op_stat_write (one_pk_flow_hndl, 1.0);
		op_stat_write (one_pk_flow_hndl, 0.0);
		}		

	/* Update the filter height statistic.									*/
	op_stat_write (filter_height_hndl, process_state_ptr->filter_height);

	FOUT;
	}

static unsigned int
rpg_flow_dest_addr_determine (void)
	{
	double				uniform_outcome, total_weight = 0.0;
	int					i, record_count;
	RpgT_Dest_Record**	dest_ptr_array;
	
	/** This function chooses a destination from destination table for all	**/
	/** the packets that will be generated within a certain flow. If the	**/
	/** table offers multiple destination, one is randomly selected based	**/
	/** on their relative weights.											**/
	FIN (rpg_flow_dest_addr_determine (void));

	/* Generate a random number between 0 and 1.							*/
	uniform_outcome = op_dist_uniform (1.0);

	/* Deference the pointers for quicker access within the fucntion.		*/
	record_count   = dest_recs_ptr->num_records;
	dest_ptr_array = dest_recs_ptr->dest_rec_ptr_array;

	/* Using the random number and the normalized destination selection		*/
	/* weights, choose a destination.										*/
	for (i = 0; i < record_count; i++)
		{
		total_weight += dest_ptr_array [i]->weight;
		if (total_weight > uniform_outcome)
			FRET (dest_ptr_array [i]->address);
		}

	/* Unless some precision is lost because of multiple "double"			*/
	/* operations, this line should be never executed. Just return the		*/
	/* address of the last record.											*/
	FRET (dest_ptr_array [i - 1]->address);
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
	void rpg_flow (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_rpg_flow_init (int * init_block_ptr);
	void _op_rpg_flow_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_rpg_flow_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_rpg_flow_alloc (VosT_Obtype, int);
	void _op_rpg_flow_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
rpg_flow (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (rpg_flow ());

		{
		/* Temporary Variables */
		Boolean		extended_flow;
		int			intrpt_type;
		int			intrpt_code;
		double		current_time;
		char		filename [64];
		char		dirname [512];
		char		ip_addr_str [IPC_ADDR_STR_LEN];
		/* End of Temporary Variables */


		FSM_ENTER ("rpg_flow")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "rpg_flow [init enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_flow [init enter execs]", state0_enter_exec)
				{
				/* Obtain the process related information provided by the parent.		*/
				process_state_ptr = (RpgT_Process_State *)	op_pro_argmem_access ();
				
				/* Store the child index number assigned by the parent process.			*/
				index = process_state_ptr->child_index;
				
				/* Store the frequently used information into state variables for		*/
				/* quicker access.														*/
				pr_type          = process_state_ptr->type;
				op_mode          = process_state_ptr->operation_mode;
				pk_size_dist_ptr = process_state_ptr->pksize_dist_ptr;
				outstrm          = process_state_ptr->outstrm_to_low;
				dest_recs_ptr    = process_state_ptr->dest_table_ptr;
				tos				 = process_state_ptr->type_of_service;
				
				/* Choose the tpye of ICI to be associated with generated and forwarded	*/
				/* packets based on the operation mode.									*/
				if (op_mode == RpgC_Over_MAC)
					pk_fwd_iciptr = op_ici_create ("mac_request");
				else
					pk_fwd_iciptr = op_ici_create ("ip_encap_req_v4");
				
				/* Register the statistics that will be maintained by this model.		*/
				flow_duration_hndl     = op_stat_reg ("RPG.Flow Duration (secs)",                   OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				flow_packet_count_hndl = op_stat_reg ("RPG.Packets per Flow (packets)",             OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				filter_height_hndl     = op_stat_reg ("RPG.Flow Packet Arrival Rate (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				one_pk_flow_hndl       = op_stat_reg ("RPG.One-Packet-Flow Count",                  OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/* Register the "sent" statistics that will be updated by this source.	*/
				/* All these statistics are maintained under a single data structure.	*/
				sent_stats_hndl_ptr = (RpgT_Sent_Stathandles *) op_prg_mem_alloc (sizeof (RpgT_Sent_Stathandles));
				sent_stats_hndl_ptr->local_packets_sent_hndl  = op_stat_reg ("RPG.Traffic Sent (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				sent_stats_hndl_ptr->local_bits_sent_hndl	  = op_stat_reg ("RPG.Traffic Sent (bits/sec)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				sent_stats_hndl_ptr->global_packets_sent_hndl = op_stat_reg ("RPG.Traffic Sent (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL); 
				sent_stats_hndl_ptr->global_bits_sent_hndl	  = op_stat_reg ("RPG.Traffic Sent (bits/sec)",    OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				/* Check whether we need to record flow related information also into	*/
				/* a file. Since it is a global setting, do it only once.				*/
				if (rpg_flow_sim_attrs_read == OPC_FALSE)
					{
					/* We are the first. Read the attribute if it exists (otherwise the	*/
					/* default value is OPC_FALSE).										*/
					if (op_ima_sim_attr_exists ("RPG Flow Info File") == OPC_TRUE)
						{
						/* Read the specified filename.									*/
						op_ima_sim_attr_get (OPC_IMA_STRING, "RPG Flow Info File", filename);
				
						/* Check whether the feature is enabled.						*/
						if (strcmp (filename, "Not Used") != 0)
							{
							/* The feature is enabled. Set the flag.					*/
							rpg_flow_info_file = OPC_TRUE;
				
							/* Attach the ".gdf" suffix to the file name.				*/
							strcat (filename, ".gdf");
				
							/* Obtain the directory name.								*/
							oms_tan_primary_model_dir_name_get (dirname);
				
							/* Create the full path to the name of the file to be 		*/
							/* opened and open the file for writing.					*/
							strcat (dirname, "/");
							strcat (dirname, filename);
							rpg_flow_file_ptr = fopen (dirname, "w");
				
							/* Make sure the file pointer is properly set.				*/
							if (rpg_flow_file_ptr == OPC_NIL)
								op_sim_end ("Error: Unable to open file to record flow information with the name", dirname, "", "");
				
							/* Write the header information into the file.				*/
							fprintf (rpg_flow_file_ptr, "***** Globally Recorded Detailed Flow Information *****\n");
							fprintf (rpg_flow_file_ptr, "Start Time   End Time   Durations (s)  # of Packets  Total Bits   Destination\n");
							fprintf (rpg_flow_file_ptr, "==========   ========   =============  ============  ===========  ===========\n");
							}
						}
				
					/* Switch the flag.													*/
					rpg_flow_sim_attrs_read = OPC_TRUE;
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "rpg_flow [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, FLOW_START;, "default", "FLOW_START", "init", "FLOW_ON", "tr_0", "rpg_flow [init -> FLOW_ON : default / FLOW_START]")
				/*---------------------------------------------------------*/



			/** state (FLOW_ON) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "FLOW_ON", state1_enter_exec, "rpg_flow [FLOW_ON enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_flow [FLOW_ON enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"rpg_flow")


			/** state (FLOW_ON) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "FLOW_ON", "rpg_flow [FLOW_ON exit execs]")
				FSM_PROFILE_SECTION_IN ("rpg_flow [FLOW_ON exit execs]", state1_exit_exec)
				{
				/* Determine the type and code of the received interrupt.			*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* Store the current time, which will be used later.				*/
				current_time = op_sim_time ();
				
				/* In case of FLOW_END check whether we should extend the flow		*/
				/* duration.														*/
				if (intrpt_code == RPGC_FLOW_END)
					{
					/* We extend a flow if the time elapsed since the last packet	*/
					/* sent is more than our mean packet interarrival time. If we 	*/
					/* extend a flow, we extend it until the scheduled arrival time	*/
					/* of the first packet that would arrive after the original		*/
					/* ending time of the flow. If we don't extend the flow, then	*/
					/* then we shorten the flow down to the time of last packet		*/
					/* generation so that the average flow duration remains same.	*/
					if ((op_ev_valid (next_pk_evh)) && (current_time - time_last_packet_sent >= mean_pk_arrival / 2.0))
						{
				    	/* We are extending the flow. Scehdule a new interrupt for	*/
						/* the end of the extended flow.							*/
						extended_flow = OPC_TRUE;
						op_intrpt_schedule_self (time_next_packet_send, RPGC_FLOW_END);
				
						/* Set the flow duration to its new value.					*/
						flow_duration += time_next_packet_send - current_time;
						}
					else
						{
						/* We are not extending the flow. We assume that the flow	*/
						/* has ended when we sent the last packet. Adjust the flow	*/
						/* duration value.											*/
						extended_flow = OPC_FALSE;
						flow_duration = flow_duration - (current_time - time_last_packet_sent);
				
						/* Make sure it is not negative because of float aritmetic	*/
						/* since one packet flows have zero second duration.		*/
						if (flow_duration < 0.0)
							flow_duration *= -1.0;
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (FLOW_ON) transition processing **/
			FSM_PROFILE_SECTION_IN ("rpg_flow [FLOW_ON trans conditions]", state1_trans_conds)
			FSM_INIT_COND (FLOW_END)
			FSM_TEST_COND (PACKET_GENERATE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("FLOW_ON")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "FLOW_END", "", "FLOW_ON", "FLOW_OFF", "tr_1", "rpg_flow [FLOW_ON -> FLOW_OFF : FLOW_END / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "PACKET_GENERATE", "", "FLOW_ON", "GENERATE", "tr_6", "rpg_flow [FLOW_ON -> GENERATE : PACKET_GENERATE / ]")
				FSM_CASE_TRANSIT (2, 1, state1_enter_exec, ;, "default", "", "FLOW_ON", "FLOW_ON", "tr_10", "rpg_flow [FLOW_ON -> FLOW_ON : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (FLOW_OFF) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "FLOW_OFF", state2_enter_exec, "rpg_flow [FLOW_OFF enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_flow [FLOW_OFF enter execs]", state2_enter_exec)
				{
				/* Cancel the interrupt for the next packet generation, since the		*/
				/* packet flow is over.													*/
				if (op_ev_valid (next_pk_evh) == OPC_TRUE)
					op_ev_cancel (next_pk_evh);
				
				/* Add the numbers of this flow to the flow statistics.					*/
				op_stat_write (flow_packet_count_hndl, flow_packet_count);
				op_stat_write (flow_duration_hndl,     flow_duration);
				if (flow_packet_count == 1)
					{
					op_stat_write (one_pk_flow_hndl, 1.0);
					op_stat_write (one_pk_flow_hndl, 0.0);
					}
				
				/* If the feature is enabled, also write flow related information into	*/
				/* the provided file.													*/
				if (rpg_flow_info_file == OPC_TRUE)
					{
					/* Destination address format changes based on our operation mode.	*/
					if (op_mode == RpgC_Over_MAC)
						fprintf (rpg_flow_file_ptr, "%9.3f  %9.3f       %7.3f       %5d       %9.0f     %6u\n",
								 current_time - flow_duration,  current_time, flow_duration, flow_packet_count, flow_bit_count, dest_addr);
					else
						{
						/* We are operating over IP module.								*/
						ip_address_print (ip_addr_str, dest_addr);
						fprintf (rpg_flow_file_ptr, "%9.3f  %9.3f       %7.3f       %5d       %9.0f      %s\n",
								 current_time - flow_duration,  current_time, flow_duration, flow_packet_count, flow_bit_count, ip_addr_str);
						}
					}	
				
				/* Notify the parent process about completing the current flow.			*/
				op_intrpt_schedule_process (op_pro_parent (op_pro_self ()), op_sim_time (), index);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"rpg_flow")


			/** state (FLOW_OFF) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "FLOW_OFF", "rpg_flow [FLOW_OFF exit execs]")
				FSM_PROFILE_SECTION_IN ("rpg_flow [FLOW_OFF exit execs]", state2_exit_exec)
				{
				/* Obtain the process related information provided by the parent to be	*/
				/* used fot the flow that we are about to start.						*/
				process_state_ptr = (RpgT_Process_State *)	op_pro_argmem_access ();
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (FLOW_OFF) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, FLOW_START;, "default", "FLOW_START", "FLOW_OFF", "FLOW_ON", "tr_2", "rpg_flow [FLOW_OFF -> FLOW_ON : default / FLOW_START]")
				/*---------------------------------------------------------*/



			/** state (GENERATE) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "GENERATE", state3_enter_exec, "rpg_flow [GENERATE enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_flow [GENERATE enter execs]", state3_enter_exec)
				{
				/* Time to generate a packet. Create and send it to the lower layer.*/
				flow_bit_count += (double) rpg_pk_send (pk_size_dist_ptr, op_mode, dest_addr, pk_fwd_iciptr, outstrm, sent_stats_hndl_ptr, tos);
				
				/* Increment the number of packets generated within this flow and	*/
				/* update the time when the last packet of the flow was sent.		*/
				flow_packet_count++;
				time_last_packet_sent = current_time; 
				
				/* Schedule the creation of the flow's next packet.					*/
				time_next_packet_send = time_last_packet_sent + op_dist_exponential (mean_pk_arrival);
				next_pk_evh = op_intrpt_schedule_self (time_next_packet_send, RPGC_PACKET_GENERATE);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (GENERATE) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "GENERATE", "rpg_flow [GENERATE exit execs]")


			/** state (GENERATE) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "GENERATE", "FLOW_ON", "tr_7", "rpg_flow [GENERATE -> FLOW_ON : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"rpg_flow")
		}
	}




void
_op_rpg_flow_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_rpg_flow_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__;
#endif

	FIN_MT (_op_rpg_flow_terminate ())

	if (1)
		{

		/* Termination Block */

		BINIT
		{
		/* If we are recording flow information also into a file, then close	*/
		/* the file.															*/
		if (rpg_flow_info_file == OPC_TRUE)
			{
			/* Close the file.													*/
			fclose (rpg_flow_file_ptr);
		
			/* Switch the flag so that no other process tries to close the same	*/
			/* file again.														*/
			rpg_flow_info_file = OPC_FALSE;
			}
		}

		/* End of Termination Block */

		}
	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_rpg_flow_svar function. */
#undef index
#undef process_state_ptr
#undef next_pk_evh
#undef mean_pk_arrival
#undef flow_duration_hndl
#undef flow_packet_count_hndl
#undef filter_height_hndl
#undef one_pk_flow_hndl
#undef flow_packet_count
#undef flow_bit_count
#undef time_last_packet_sent
#undef time_next_packet_send
#undef flow_duration
#undef flow_end
#undef dest_addr
#undef pk_size_dist_ptr
#undef dest_recs_ptr
#undef op_mode
#undef pr_type
#undef outstrm
#undef pk_fwd_iciptr
#undef sent_stats_hndl_ptr
#undef tos

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_rpg_flow_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_rpg_flow_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (rpg_flow)",
		sizeof (rpg_flow_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_rpg_flow_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	rpg_flow_state * ptr;
	FIN_MT (_op_rpg_flow_alloc (obtype))

	ptr = (rpg_flow_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "rpg_flow [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_rpg_flow_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	rpg_flow_state		*prs_ptr;

	FIN_MT (_op_rpg_flow_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (rpg_flow_state *)gen_ptr;

	if (strcmp ("index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->index);
		FOUT
		}
	if (strcmp ("process_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->process_state_ptr);
		FOUT
		}
	if (strcmp ("next_pk_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->next_pk_evh);
		FOUT
		}
	if (strcmp ("mean_pk_arrival" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mean_pk_arrival);
		FOUT
		}
	if (strcmp ("flow_duration_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_duration_hndl);
		FOUT
		}
	if (strcmp ("flow_packet_count_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_packet_count_hndl);
		FOUT
		}
	if (strcmp ("filter_height_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->filter_height_hndl);
		FOUT
		}
	if (strcmp ("one_pk_flow_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->one_pk_flow_hndl);
		FOUT
		}
	if (strcmp ("flow_packet_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_packet_count);
		FOUT
		}
	if (strcmp ("flow_bit_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_bit_count);
		FOUT
		}
	if (strcmp ("time_last_packet_sent" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->time_last_packet_sent);
		FOUT
		}
	if (strcmp ("time_next_packet_send" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->time_next_packet_send);
		FOUT
		}
	if (strcmp ("flow_duration" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_duration);
		FOUT
		}
	if (strcmp ("flow_end" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_end);
		FOUT
		}
	if (strcmp ("dest_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_addr);
		FOUT
		}
	if (strcmp ("pk_size_dist_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_size_dist_ptr);
		FOUT
		}
	if (strcmp ("dest_recs_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_recs_ptr);
		FOUT
		}
	if (strcmp ("op_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->op_mode);
		FOUT
		}
	if (strcmp ("pr_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pr_type);
		FOUT
		}
	if (strcmp ("outstrm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outstrm);
		FOUT
		}
	if (strcmp ("pk_fwd_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_fwd_iciptr);
		FOUT
		}
	if (strcmp ("sent_stats_hndl_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sent_stats_hndl_ptr);
		FOUT
		}
	if (strcmp ("tos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tos);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

