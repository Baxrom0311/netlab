/* PROVENANCE: the reference's own process model umts/umts_layer1_mgr.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m umts_layer1_mgr -mod_dirs C:\Users\Docker\nlgen_pr
 * (102685 bytes, 2497 lines as generated; sha256 43a2bea48e794d4b6464d6011f0ef3f7a36a9556ad795039744dec7735d43802).
 * The installation ships this model as a .pr.m only. Manifest row: model `umts_layer1_mgr` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: umts_layer1_mgr.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char umts_layer1_mgr_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA4E 6B2AFA4E 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/** Include files.									**/
#include				<umts_defs.h>
#include				<umts_support.h>
#include				<umts_pathloss_file_support.h>
#include				<oms_pr.h>
#include                <oms_dim_stat_support.h>
#include				<math.h>

/** Special values.									**/

/* Shortest time for the next location check, which	*/
/* is same of one frame duration (= 10 ms).			*/
#define	MIN_LOC_UPDATE_PERIOD		0.010

#define	MAX_LOC_UPDATE_PERIOD		3.0

#define	UMTSC_PRECISION_RECOVERY	0.0000001 

/** Stream indices.									**/
#define	STRM_TO_GMM				0

/** Self interrupt codes.							**/
#define	INIT_END				-1
#define	LOCATION_UPDATE			-2

/** State transition macros.						**/
#define	MOBILE_NODE			(own_type == OPC_OBJTYPE_NDMOB)

#define	FIXED_NODE			(own_type == OPC_OBJTYPE_NDFIX)

#define	TABLE_UPDATE_REQ	(delta_d >= update_threshold)

#define SET_UPDATE_REQ		(monitored_set_size > 0 && current_time - node_b_eval_time >= UMTSC_CPICH_MEASURE_PERIOD) && (cell_state == UmtsC_Ue_Cell_DCH)

#define	LOCATION_UPDATE_REQ	(intrpt_type == OPC_INTRPT_SELF)

#define	SET_RECONFIG_REQ	(intrpt_type == OPC_INTRPT_REMOTE) 

/** Data structures used within this process model.	**/

/* Enumerated type used to specify the status of	*/
/* a cell in the Active or Monitored Set.			*/
typedef enum UmtsT_L1mgr_Cell_Status
	{
	UmtsC_No_Event,
	UmtsC_Add,							/* Event 1A	*/		
	UmtsC_Remove,						/* Event 1B	*/
	UmtsC_Replace						/* Event 1C	*/
	} UmtsT_L1mgr_Cell_Status;

/* Data structure for cell context that is used to	*/
/* represent the cells in the Active and Monitored	*/
/* Sets.											*/
typedef struct UmtsT_L1mgr_Cell_Context
	{
	int							cell_index;
	double						ec_no;
	UmtsT_L1mgr_Cell_Status		status;
	} UmtsT_L1mgr_Cell_Context;

/** Static Data Members	**/
static int		total_cn_count;
static int*		cn_id_array;				/* CN IDs for the core networks	*/
static int** 	cell_index_stat_index_map;	/* Cell index to pilot channel power stat mapping,	*/
											/* for different core networks.	Its dimensions are 	*/
											/* total_cn_count by global_cell_count.				*/

static Boolean	cell_index_stat_index_mapping_done = OPC_FALSE;
static int*		num_cells_per_cn;

/** Function prototypes.							**/
static void				umts_layer1_mgr_sets_create_init (void);
static double			umts_layer1_mgr_node_b_ecno_compute (int node_b_index);
static double			umts_layer1_mgr_ecno_calculate (double rcvd_power, double inoise, double bkgnoise);
static void				umts_layer1_mgr_monitored_set_sort (void);
static void				umts_layer1_mgr_active_set_sort (void);
static void				umts_layer1_mgr_set_entry_swap (UmtsT_L1mgr_Cell_Context* first_set_array, int first_pos, UmtsT_L1mgr_Cell_Context* second_set_array, int second_pos);
static Boolean			umts_layer1_mgr_handover_events_check (void);
static double			umts_layer1_mgr_distance_compute (double loc1_x_pos, double loc1_y_pos, double loc1_z_pos, double loc2_x_pos, double loc2_y_pos, double loc2_z_pos);
static double			umts_layer1_mgr_speed_compute (double old_x_pos, double old_y_pos, double old_z_pos, double new_x_pos, double new_y_pos, double new_z_pos, double starting_time);
static void				umts_layer1_mgr_sets_print (void);
static void				umts_layer1_mgr_sim_end (const char* msg1, const char* msg2, const char* msg3);

static void				umts_layer1_mgr_cn_count_compute ();
static void				umts_layer1_mgr_cell_index_stat_index_map_init ();
static void				umts_layer1_mgr_stat_index_assign ();
static void             umts_layer1_mgr_pilot_ch_power_stat_write (int cell_index, double db_power);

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
	Objid	                  		self_id                                         ;	/* Object ID of the surrounding module.		 */
	Objid	                  		node_id                                         ;	/* Object ID of the surrounding node model.	 */
	OmsT_Pr_Handle	         		own_process_record_hdl                          ;	/* Handle to our own process record in		 */
	                        		                                                	/* global process registery.				         */
	double	                 		x_pos                                           ;	/* Cartesian X coordinate of the location	 */
	                        		                                                	/* of the surrounding node, when the		     */
	                        		                                                	/* radio communication tables are updated	 */
	                        		                                                	/* for this node for the last time.			     */
	double	                 		y_pos                                           ;	/* Cartesian Y coordinate of the location	 */
	                        		                                                	/* of the surrounding node, when the		     */
	                        		                                                	/* radio communication tables are updated	 */
	                        		                                                	/* for this node for the last time.			     */
	double	                 		z_pos                                           ;	/* Cartesian Z coordinate of the location	 */
	                        		                                                	/* of the surrounding node, when the		     */
	                        		                                                	/* radio communication tables are updated	 */
	                        		                                                	/* for this node for the last time.			     */
	double	                 		update_threshold                                ;	/* The distance threshold to update the		   */
	                        		                                                	/* parts of the tables related to this UE.	 */
	double	                 		cur_x_pos                                       ;	/* Cartesian X coordinate of the location	 */
	                        		                                                	/* of the surrounding node, when the last	 */
	                        		                                                	/* location information is obtained.		     */
	double	                 		cur_y_pos                                       ;	/* Cartesian Y coordinate of the location	 */
	                        		                                                	/* of the surrounding node, when the last	 */
	                        		                                                	/* location information is obtained.		     */
	double	                 		cur_z_pos                                       ;	/* Cartesian Z coordinate of the location	 */
	                        		                                                	/* of the surrounding node, when the last	 */
	                        		                                                	/* location information is obtained.		     */
	double	                 		location_update_time                            ;	/* Simulation time when we obtained our		 */
	                        		                                                	/* last location information.				         */
	int	                    		own_ue_index                                    ;	/* The index of the IMSI of the surrounding	 */
	                        		                                                	/* UE node in the IMSI address pool. This	   */
	                        		                                                	/* index is used to access the records of	   */
	                        		                                                	/* this UE in global arrays.				             */
	int	                    		own_imsi                                        ;	/* The IMSI value of the surrounding UE.	 */
	UmtsT_L1mgr_Cell_Context*			active_set_array                                ;	/* Cell context array for active set.		 */
	UmtsT_L1mgr_Cell_Context*			monitored_set_array                             ;	/* Cell context array for monitored set.	 */
	Boolean	                		soft_supported                                  ;	/* Flag to indicate whether this UE			 */
	                        		                                                	/* supports soft handovers.					       */
	int	                    		active_set_size                                 ;	/* The maximum number of Node-B's that can	  */
	                        		                                                	/* exist in the active set for a gievn time. */
	int	                    		active_set_count                                ;	/* The number of Node-B's that are			 */
	                        		                                                	/* currently in the Active Set.				   */
	int	                    		monitored_set_size                              ;	/* The highest size that the monitored set	 */
	                        		                                                	/* can reach (i.e. when the size of the		   */
	                        		                                                	/* active set is one).						                */
	double	                 		rx_bkgnoise                                     ;	/* Receiver background noise to be used in	 */
	                        		                                                	/* Ec/No computations.						                */
	Boolean	                		debug_mode                                      ;	/* Flag that indicates whether the			     */
	                        		                                                	/* simulation is running in debug mode.		 */
	double	                 		node_b_eval_time                                ;	/* Last simulation time when the Ec/No		     */
	                        		                                                	/* values of all Node-B's in the Active and	 */
	                        		                                                	/* Monitored sets were obtained, the sets	   */
	                        		                                                	/* were re-sorted and necessary measurement	 */
	                        		                                                	/* reports sent to RNC, if triggered by the	 */
	                        		                                                	/* new conditions.							                    */
	Stathandle*	            		active_set_add_shptr                            ;	/* Pointer to the GMM stathandle for the	    */
	                        		                                                	/* IDs of the cells added to the Active Set. */
	Stathandle*	            		active_set_remove_shptr                         ;	/* Pointer to the GMM stathandle for the	    */
	                        		                                                	/* IDs of the cells removed from the Active	 */
	                        		                                                	/* Set.										                            */
	double	                 		md_threshold                                    ;	/* Soft handover algorithm parameter AS_Th	  */
	                        		                                                	/* defined in section 5.1.4.2 of 3GPP		      */
	                        		                                                	/* document TR 25.922 (v3.5.0 Release-1999). */
	double	                 		md_hysteresis                                   ;	/* Soft handover algorithm parameter		       */
	                        		                                                	/* AS_Th_Hyst defined in section 5.1.4.2 of	 */
	                        		                                                	/* 3GPP document TR 25.922 (v3.5.0			        */
	                        		                                                	/* Release-1999).							                     */
	double	                 		rep_hysteresis                                  ;	/* Soft handover algorithm parameter		     */
	                        		                                                	/* AS_Rep_Hyst defined in section 5.1.4.2	 */
	                        		                                                	/* of 3GPP document TR 25.922 (v3.5.0		    */
	                        		                                                	/* Release-1999).							                   */
	OmsT_Dim_Stat_Handle*	  		stat_pilot_channel_power                        ;	/* Statistic for tracking the power of the pilot channels. */
	int	                    		monitored_plus_active_set_size                  ;	/* monitored_set_size + active_set_size */
	int	                    		cn_id                                           ;	/* ID for the core network that this UE is connected to. */
	int	                    		cn_index                                        ;	/* Index for referrring to the core networks -- used when writing the pilot channel Ec/No stat. */
	char	                   		ue_name [128]                                   ;
	OmsT_Dim_Stat_Handle*	  		stat_pilot_channel_active_set_power             ;	/* Pilot Channel Ec/No for the ACtive Set only (dB) */
	OmsT_Dim_Stat_Handle*	  		stat_highest_power_active_set_cell_id           ;	/* Cell ID corresponding to the Active Set */
	UmtsT_Ue_Cell_State	    		cell_state                                      ;	/* Stores the UE cell state: CELL_DCH or CELL_FACH. */
	} umts_layer1_mgr_state;

#define self_id                 		op_sv_ptr->self_id
#define node_id                 		op_sv_ptr->node_id
#define own_process_record_hdl  		op_sv_ptr->own_process_record_hdl
#define x_pos                   		op_sv_ptr->x_pos
#define y_pos                   		op_sv_ptr->y_pos
#define z_pos                   		op_sv_ptr->z_pos
#define update_threshold        		op_sv_ptr->update_threshold
#define cur_x_pos               		op_sv_ptr->cur_x_pos
#define cur_y_pos               		op_sv_ptr->cur_y_pos
#define cur_z_pos               		op_sv_ptr->cur_z_pos
#define location_update_time    		op_sv_ptr->location_update_time
#define own_ue_index            		op_sv_ptr->own_ue_index
#define own_imsi                		op_sv_ptr->own_imsi
#define active_set_array        		op_sv_ptr->active_set_array
#define monitored_set_array     		op_sv_ptr->monitored_set_array
#define soft_supported          		op_sv_ptr->soft_supported
#define active_set_size         		op_sv_ptr->active_set_size
#define active_set_count        		op_sv_ptr->active_set_count
#define monitored_set_size      		op_sv_ptr->monitored_set_size
#define rx_bkgnoise             		op_sv_ptr->rx_bkgnoise
#define debug_mode              		op_sv_ptr->debug_mode
#define node_b_eval_time        		op_sv_ptr->node_b_eval_time
#define active_set_add_shptr    		op_sv_ptr->active_set_add_shptr
#define active_set_remove_shptr 		op_sv_ptr->active_set_remove_shptr
#define md_threshold            		op_sv_ptr->md_threshold
#define md_hysteresis           		op_sv_ptr->md_hysteresis
#define rep_hysteresis          		op_sv_ptr->rep_hysteresis
#define stat_pilot_channel_power		op_sv_ptr->stat_pilot_channel_power
#define monitored_plus_active_set_size		op_sv_ptr->monitored_plus_active_set_size
#define cn_id                   		op_sv_ptr->cn_id
#define cn_index                		op_sv_ptr->cn_index
#define ue_name                 		op_sv_ptr->ue_name
#define stat_pilot_channel_active_set_power		op_sv_ptr->stat_pilot_channel_active_set_power
#define stat_highest_power_active_set_cell_id		op_sv_ptr->stat_highest_power_active_set_cell_id
#define cell_state              		op_sv_ptr->cell_state

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	umts_layer1_mgr_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((umts_layer1_mgr_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
umts_layer1_mgr_sets_create_init (void)
	{
	int*	matching_node_b_array;
	int		i, j, k;
	Boolean	node_b_not_found = OPC_TRUE;
	/* This local variable is use to to prevent an inter-RNC 		*/
	/* handover.													*/
	int		serving_rnc_id;

	/** This function creates and initializes the Active and		**/
	/** Monitored Sets that are managed by this layer-1 manager for	**/
	/** the surrounding UE in order to evaluate different cells in	**/
	/** the environment and to check for the events that will		**/
	/** trigger handovers through measurement reports. Initially	**/
	/** the Active Set consists of one cell: the cell of the Node-B	**/
	/** that is closest to us (UE) at the beginning of the			**/
	/** simulation. Similarly, the initial Monitored Set contains	**/
	/** all the other cells that are connected to the SGSN (CN) to	**/
	/** which also the cell in the Active Set is connected.			**/
	FIN (umts_layer1_mgr_sets_create_init ());
	
	/* Allocate memory for the active set array.					*/
	active_set_array = (UmtsT_L1mgr_Cell_Context *) op_prg_mem_alloc (active_set_size * sizeof (UmtsT_L1mgr_Cell_Context));
	
	/* Initially there is only one entry in the active set.			*/
	active_set_count = 1;
	
	/* Compute the receiver background noise to be used in Ec/No	*/
	/* computations.												*/
	rx_bkgnoise = umts_support_ue_rx_bkgnoise_compute (own_ue_index, UMTSC_UE_NOISE_FIGURE);
	
	/* Allocate memory for the temporary array.						*/
	matching_node_b_array = (int *) op_prg_mem_alloc (global_cell_count * sizeof (int));
	
	/* Go over the global list of all Node-B's. The Node-B's with	*/
	/* the same CN ID will compose our monitored set. The one in	*/
	/* this monitored set, with which we are initially associated	*/
	/* will embody our initial active set.							*/
	
	/* CN ID information (cn_ID) is used to	detect the Node-Bs 		*/
	/* that are part of the same IP network.						*/
	
	/* Check if inter-RNC handovers are supported.					*/
	if (!UMTSC_INTER_RNC_HANDOVER_SUPPORTED)
		{
		/* Avoiding inter-RNC handovers. We will also check to make	*/
		/* sure that only cells with the same serving RNC as the 	*/
		/* cell in the active set are added to the monitored set. 	*/
		/* In this way, a cell will never request to add a cell to	*/
		/* the active set which is served by a different RNC thus	*/
		/* avoiding the op_sim_end that would otherwise follow.		*/
		for (i = 0; i < global_cell_count; i++)
			{
			if (node_b_not_found)
				{
				for (j = global_list_ues_per_node_b [i].num_of_ues - 1; j >= 0; j--)
					{
					if (global_list_ues_per_node_b [i].list_of_ues [j].node_objid == node_id)
						{
						/* We found our own Node-B. Make it the		*/
						/* entry of the current active set.			*/
						active_set_array [0].cell_index = i;
						active_set_array [0].ec_no      = umts_layer1_mgr_node_b_ecno_compute (i);
						active_set_array [0].status     = UmtsC_No_Event;
					
						/* Reset the "not found" flag.				*/
						node_b_not_found = OPC_FALSE;
					
						/* We have found primary cell. Therefore	*/
						/* quit this loop.							*/
						break;
						}
					}
				}
			}
	
		if (!node_b_not_found)
			{
			/* Store the serving RNC ID for comparisons for the		*/
			/* monitored set.										*/
			serving_rnc_id = global_list_cellid_index_to_rnc_id [active_set_array [0].cell_index];
			
			for (i = 0; i < global_cell_count; i++)
				{
				for (j = 0; j < global_list_ues_per_node_b [i].cn_ID_count; j++)
					{
					if ((global_list_ues_per_node_b [i].cn_ID [j] == cn_id) && (global_list_cellid_index_to_rnc_id [i] == serving_rnc_id))
						{
						/* Do not add primary cell to monitored set.*/
						if (i == active_set_array [0].cell_index)
							{
							continue;
							}
						else
							{
							matching_node_b_array [monitored_set_size++] = i;
							}
						}
					}
				}
			}
		}
	else
		{
		/* This code will be use for inter-RNC handovers.			*/
		for (i = 0; i < global_cell_count; i++)
			{
			for (k = 0; k < global_list_ues_per_node_b [i].cn_ID_count; k++)
				{
				if (global_list_ues_per_node_b [i].cn_ID [k] == cn_id)
					{
					/* We are in the same IP network with this		*/
					/* Node-B.										*/
				
					/* Increment the monitored set count and store  */
					/* the cell	index.								*/
					matching_node_b_array [monitored_set_size++] = i;
			
					/* Check whether we are already associated with */
					/* this	Node-B.									*/
					if (node_b_not_found)
						{
						for (j = global_list_ues_per_node_b [i].num_of_ues - 1; j >= 0; j--)
							{
							if (global_list_ues_per_node_b [i].list_of_ues [j].node_objid == node_id)
								{
								/* We found our own Node-B. Make it	*/
								/* the entry of the current active	*/
								/* set.								*/
								active_set_array [0].cell_index = i;
								active_set_array [0].ec_no      = umts_layer1_mgr_node_b_ecno_compute (i);
								active_set_array [0].status     = UmtsC_No_Event;
						
								/* Adjust the size of the monitored	*/
								/* set.								*/
								monitored_set_size--;
						
								/* Reset the "not found" flag.		*/
								node_b_not_found = OPC_FALSE;
								}
							}
						}
					}
				}
			}
		}
	
	/* Make sure that we found the Node-B that is closest to us,	*/
	/* which has to be in our active set by this time.			   	*/
	if (node_b_not_found)
		umts_layer1_mgr_sim_end ("Closest Node-B not found.", "An internal error if the network model contains", 
			                     "at least one Node-B node.");
	
	/* At this point we know the number of Node-B in our IP network	*/
	/* and their cell indexes. Hence, create our monitored set		*/
	/* based on this information.									*/
	if (monitored_set_size == 0)
		{
		/* Special case: There is no other Node-B in the network	*/
		/* into whose cell this UE can move. As a result of that,	*/
		/* we don't need to perform any physical layer (CPICH)		*/
		/* monitoring and Node-B evaluation for handover procedures.*/
		}
	else
		{
		/* Allocate memory for the Monitored Set.					*/
		monitored_set_array = (UmtsT_L1mgr_Cell_Context *) op_prg_mem_alloc (monitored_set_size * sizeof (UmtsT_L1mgr_Cell_Context));

		/* Populate the entires in the set.							*/
		for (i = 0; i < monitored_set_size; i++)
			{
			monitored_set_array [i].cell_index = matching_node_b_array [i];
			monitored_set_array [i].ec_no      = umts_layer1_mgr_node_b_ecno_compute (matching_node_b_array [i]);
			monitored_set_array [i].status     = UmtsC_No_Event;
			}
		
		/* Sort the Monitored Set so that the Node-B with the best	*/
		/* (highest) Ec/No in the set becomes the first one in the	*/
		/* array, and the rest of the array is also sorted in		*/
		/* decreasing order of Ec/No values.						*/		
		umts_layer1_mgr_monitored_set_sort ();
		}
	
	/* Free the memory allocated for the temporary array.			*/
	op_prg_mem_free (matching_node_b_array);
	
	FOUT;
	}

static double
umts_layer1_mgr_node_b_ecno_compute (int node_b_index)
	{
	double	tx_power;
	double	inoise;
	double	rcvd_power, new_rcvd_power;
	double	ec_no, new_ec_no;
	int		i, repeater_index;
	double	repeater_bkgnoise_raw;
	
	/** This function computes the measured Ec/No value of the		**/
	/** CPICH channel of the Node-B whose global index is provided.	**/
	/** The return value is typically used for the comparison of	**/
	/** different Node-Bs.											**/
	FIN (umts_layer1_mgr_node_b_ecno_compute (node_b_index));

	/* First compute the received power from given Node-B.			*/

	/* First read the Node-B's CPICH transmission power.			*/
	tx_power = global_node_b_params [node_b_index].cpich_tx_power;
	
	/* Calculate received power (which will be desired power)		*/
	rcvd_power = umts_support_rcvd_power_calc (node_b_index, own_ue_index, tx_power, 
						global_downlink_connection, global_downlink_gain);

	/* Get the total downlink interference caused by other Node-B's	*/
	/* and repeaters in other cells during the last frame period.	*/
	inoise = umts_support_downlink_interference_compute (node_b_index, own_ue_index, op_sim_time () - UMTSC_FRAME_LENGTH);
	
	/* Compute the Ec/No in dB of the direct Node-B to UE link.		*/
	ec_no = umts_layer1_mgr_ecno_calculate (rcvd_power, inoise, rx_bkgnoise);

	/* Compare with the Ec/No of the same signal after passing		*/
	/* through the repeaters associated with this Node-B cell.  	*/
	/* Use the highest value as Ec/No.								*/
	if (global_repeater_count > 0)
		{
		for (i = 0; i < global_repeaters_per_nodeb_cell[node_b_index].num_associated_repeaters; i++)
			{
			repeater_index = global_repeaters_per_nodeb_cell[node_b_index].associated_repeater_indices[i];
			
			/* Calculate received power through repeater.			*/
			new_rcvd_power = umts_support_rcvd_power_through_repeater_calc (node_b_index, own_ue_index, repeater_index, tx_power, UmtsC_Downlink, 
																			&repeater_bkgnoise_raw, OPC_NIL, OPC_NIL);
			
			/* Compute Ec/No in dB of the link through repeater.	*/
			/* Include noise from repeater.							*/
			new_ec_no = umts_layer1_mgr_ecno_calculate (new_rcvd_power, inoise, rx_bkgnoise + repeater_bkgnoise_raw);

			/* If the Ec/No received through the repeater is		*/
			/* higher, use this as Ec/No.							*/
			if (new_ec_no > ec_no)
				{
				ec_no = new_ec_no;
				}
			}
		}

	/* Return the computed Ec/No value for the given Node-B.		*/
	FRET (ec_no); 
	}

static double
umts_layer1_mgr_ecno_calculate (double rcvd_power, double inoise, double bkgnoise)
	{
	double	ec_no;
	
	FIN (umts_layer1_mgr_ecno_calculate (rcvd_power, inoise, bkgnoise));

	ec_no = 10.0 * log10 (rcvd_power / (inoise + bkgnoise));
	
	FRET (ec_no);
	}

static void
umts_layer1_mgr_monitored_set_sort (void)
	{
	Boolean		sorted = OPC_FALSE;
	int			array_start;
	int			i;
	
	/** This function sorts the Monitored Set. The cells in the set **/
	/** are sorted in decreasing order of their measured CPICH		**/
	/** Ec/No values.												**/
	FIN (umts_layer1_mgr_monitored_set_sort (void));
	
	/* First determine the starting point of current monitored set	*/
	/* in the array.												*/
	array_start = active_set_count - 1;
	
	/* Make sure the current monitored set has at least two entries.*/
	if (array_start >= monitored_set_size - 1)
		{
		FOUT;
		}
	
	/* Sort the set in decreasing order of the Ec/No values.		*/
	while (!sorted)
		{
		/* Initially set the flag to TRUE in case if we don't find	*/
		/* any entry that is out of order.							*/
		sorted = OPC_TRUE;
		
		/* Go over the list and swap the ones that are out of order.*/
		for (i = array_start + 1; i < monitored_set_size; i++)
			{
			if (monitored_set_array [i - 1].ec_no < monitored_set_array [i].ec_no)
				{
				/* These entires are out of order. Swap them.		*/
				umts_layer1_mgr_set_entry_swap (monitored_set_array, i - 1, monitored_set_array, i);
				
				/* Switch the flag to indicate the change.			*/
				sorted = OPC_FALSE;
				}
			}
		}
	
	FOUT;
	}

static void
umts_layer1_mgr_active_set_sort (void)
	{
	Boolean		sorted = OPC_FALSE;
	int			i;
	
	/** This function sorts the Active Set. The cells in the set	**/
	/** are sorted in decreasing order of their measured CPICH		**/
	/** Ec/No values.												**/
	FIN (umts_layer1_mgr_active_set_sort (void));
	
	/* Make sure the current active set has at least two entries.	*/
	if (active_set_count == 1)
		{
		FOUT;
		}
	
	/* Sort the set in decerasing order of the Ec/No values.		*/
	while (!sorted)
		{
		/* Initially set the flag to TRUE in case if we don't find	*/
		/* any entry that is out of order.							*/
		sorted = OPC_TRUE;
		
		/* Go over the list and swap the ones that are out of order.*/
		for (i = 1; i < active_set_count; i++)
			{
			if (active_set_array [i - 1].ec_no < active_set_array [i].ec_no)
				{
				/* These entires are out of order. Swap them.		*/
				umts_layer1_mgr_set_entry_swap (active_set_array, i - 1, active_set_array, i);
				
				/* Switch the flag to indicate the change.			*/
				sorted = OPC_FALSE;
				}
			}
		}
	
	FOUT;
	}

static void
umts_layer1_mgr_set_entry_swap (UmtsT_L1mgr_Cell_Context* first_set_array, int first_pos,
	                            UmtsT_L1mgr_Cell_Context* second_set_array, int second_pos)
	{
	UmtsT_L1mgr_Cell_Context		temp_entry;
	
	/** This functions swaps two entries, whose positions are		**/
	/** provided, of the given arrays, which are one of two Node-B	**/
	/** sets, namely Active and Monitored Sets. The swapping can	**/
	/** also happen between two entries of the same set.			**/
	FIN (umts_layer1_mgr_set_entry_swap (first_set_array, first_pos, second_set_array, second_pos));
	
	/* First move the first one into temporary storage.				*/
	op_prg_mem_copy (&(first_set_array [first_pos]), &temp_entry, sizeof (UmtsT_L1mgr_Cell_Context));
	
	/* Make the swap: Overwrite first one with the second one.		*/
	op_prg_mem_copy (&(second_set_array [second_pos]), &(first_set_array [first_pos]), sizeof (UmtsT_L1mgr_Cell_Context));
	
	/* Finally update the first position from the temporary storage.*/
	op_prg_mem_copy (&temp_entry, &(second_set_array [second_pos]), sizeof (UmtsT_L1mgr_Cell_Context));
	
	FOUT;
	}

static Boolean
umts_layer1_mgr_handover_events_check (void)
	{
	int		temp_act_set_count;
	int		i, j;
	
	/** This function is typically called right after the Active	**/
	/** and Monitored sets are updated according to the new			**/
	/** location of the UE. It studies the order of the cells in	**/
	/** sets and checks for the situations that will trigger 1A, 1B	**/
	/** and 1C events. The function retuns TRUE if at least one		**/
	/** event is triggered. It also updates the status of the cells	**/
	/** affected by that event accordingly.							**/
	FIN (umts_layer1_mgr_handover_events_check (void));
	
	/* Create a local copy of the active set count. We update this	*/
	/* copy within the function and update the actual state			*/
	/* variables when our requests are accepted by the RNC.			*/
	temp_act_set_count = active_set_count;
	
	/* First check event 1B: Cell removal from active set.			*/
	if (active_set_count > 1)
		{
		/* Start checking from the bottom of the Active Set.		*/
		i = active_set_count - 1;
		
		/* Check for 1B condition.									*/
		while (i > 0 && active_set_array [0].ec_no - active_set_array [i].ec_no >= md_threshold + md_hysteresis)
			{
			/* The condition is satisfied. The current cell should	*/
			/* be removed from the Active Set.						*/
			active_set_array [i].status = UmtsC_Remove;
			
			/* Decrement the local active set count.				*/
			temp_act_set_count--;
			
			/* Move to the next one above in the Active Set.		*/
			i--;
			}			
		}
	
	/* If no event 1B was triggered and if the Active Set is full	*/
	/* then check for event 1C: Cell replacement between the		*/
	/* Active Set and Monitored Set.								*/
	if (temp_act_set_count == active_set_size)
		{
		/* Start with the bottom of the Active Set and the top of	*/
		/* the Monitored Set.										*/
		i = active_set_count - 1;
		j = i;
		
		/* Check for 1C condition.									*/
		while (i >= 0 && j < monitored_set_size && 
			   monitored_set_array [j].ec_no - active_set_array [i].ec_no >= rep_hysteresis)
			{
			/* The condition is satisfied. The current cell in the	*/
			/* Active Set must be replaced.							*/
			active_set_array [i].status = UmtsC_Replace;
			
			/* Move up in the Active Set and move down in the		*/
			/* Monitored Set for the next check.					*/
			i--;
			j++;
			}
		}
	
	/* If we have empty space in the Active Set then check for		*/
	/* event 1A: Cell addition to Active Set.						*/
	else
		{
		/* Start with the top of the Monitored Set.					*/
		j = active_set_count - 1;
		
		/* Check for 1A condition.									*/
		while ((temp_act_set_count < active_set_size) && (j < monitored_set_size) &&
			   (active_set_array [0].ec_no - monitored_set_array [j].ec_no <= md_threshold - md_hysteresis))
			{
			/* The condition is satisfied. The current cell in the	*/
			/* Monitored Set must be added to the Active Set.		*/
			monitored_set_array [j].status = UmtsC_Add;
			
			/* Increment the temporary count for the cells in the	*/
			/* Active Set.											*/
			temp_act_set_count++;
			
			/* Move down for the next cell in the Monitored Set.	*/
			j++;
			}
		}
	
	/* Return true if there is at least one event triggered. Check	*/
	/* the status of last entry in the Active Set and first entry	*/
	/* in the Monitored Set.										*/
	i = active_set_count - 1;
	FRET (active_set_array [i].status != UmtsC_No_Event || 
		  (i < monitored_set_size && monitored_set_array [i].status != UmtsC_No_Event));
	}

static void
umts_layer1_mgr_measurement_report_send (Boolean trace_active)
	{
	char		odb_message [128];
	int			i;
	Packet*		report_pkptr;
	List*		cell_index_lptr;
	OpT_Packet_Size			current_size, additional_size, padding;
	
	/** This function is called to send measurement reports to the	**/
	/** GMM module after the events 1A, 1B and/or 1C, which require	**/
	/** these reports, are detected in the updated Active and		**/
	/** Monitored sets. Upon receiving this message, GMM will		**/
	/** forward it to the UTRAN without touching its contents.		**/
	/** Therefore, the message is finalized within this module.		**/
	FIN (umts_layer1_mgr_measurement_report_send (trace_active));
	
	/* Indicate the preperation of the Measurement Report in a		*/
	/* debug statement if enabled.									*/
	if (trace_active)
		op_prg_odb_print_minor ("Sending Measurement Report(s) to RNC. If they are triggered,", 
								"the events of each event type are reported in a separate message.\n", OPC_NIL);
	
	/* First check whether we are reporting any 1B (cell remove) or	*/
	/* 1C (cell replace). Start from the bottom of the Active Set.	*/
	if (active_set_array [active_set_count - 1].status != UmtsC_No_Event)
		{
		/* Create the packet that will convey the report. One		*/
		/* packet is sufficient since we can't have events of type	*/
		/* 1B and 1C at the same time.								*/
		report_pkptr = op_pk_create_fmt ("umts_rrc_measurement_report");
		op_pk_nfd_set_dbl (report_pkptr, "creation_time", op_sim_time ());
	
		/* Set the message type and IMSI information for			*/
		/* identification.											*/
		op_pk_nfd_set (report_pkptr, "message_id",     UmtsC_Rrc_Measurement_Report);
		op_pk_nfd_set (report_pkptr, "measurement_id", own_imsi);
	
		/* Similarly set the event identity in the packet.			*/
		if (active_set_array [active_set_count - 1].status == UmtsC_Remove)
			op_pk_nfd_set (report_pkptr, "event_id", UmtsC_1B);
		else
			op_pk_nfd_set (report_pkptr, "event_id", UmtsC_1C);
		
		/* Create the list that will contain the IDs of the cell(s)	*/
		/* that will be involved with the event(s).					*/
		cell_index_lptr = op_prg_list_create ();
		
		/* Loop over the active set to figure out the entire list	*/
		/* of the events to be reported. Start from the bottom.		*/
		for (i = active_set_count - 1; i >= 0 && active_set_array [i].status != UmtsC_No_Event; i--)
			{
			/* Check the type of the event.							*/
			if (active_set_array [i].status == UmtsC_Remove)
				{
				/* We are reporting event 1B for the current cell.	*/
				/* Print a debug statement if enabled.				*/
				if (trace_active)
					{
					sprintf (odb_message, "Reporting Event 1B (removal of the cell from the Active Set) for the cell %d.",
							 global_list_ues_per_node_b [active_set_array [i].cell_index].cell_ID);
					op_prg_odb_print_minor (odb_message, OPC_NIL);
					}
				
				/* Add the index of the cell to the list of the		*/
				/* cell to be removed.								*/
				umts_support_integer_list_insert (cell_index_lptr, active_set_array [i].cell_index, OPC_LISTPOS_TAIL);
				}
			else  
				{
				/* We are reporting event 1C for the current cell.	*/
				/* Print a debug statement if enabled.				*/
				if (trace_active)
					{
					sprintf (odb_message, "for the cells %d (from AS) and %d (from MS).",
						     global_list_ues_per_node_b [active_set_array [i].cell_index].cell_ID,
							 global_list_ues_per_node_b [monitored_set_array [2 * active_set_count - 2 - i].cell_index].cell_ID);
					op_prg_odb_print_minor ("Reporting Event 1C (replacement of two cells between the Active and Monitored Sets)",
											odb_message, OPC_NIL);
					}

				/* Add the indices of the cells to the list of cell	*/
				/* indices.	First add the one that is replaced, and	*/
				/* the the one that is replacing.					*/
				umts_support_integer_list_insert (cell_index_lptr, active_set_array [i].cell_index, OPC_LISTPOS_TAIL);
				umts_support_integer_list_insert (cell_index_lptr, monitored_set_array [2 * active_set_count - 2 - i].cell_index, OPC_LISTPOS_TAIL);
				}
			
			/* Since we are reporting the event we can reset the	*/
			/* status of the entry.									*/
			active_set_array [i].status = UmtsC_No_Event;
			}
		
		/* We are ready to insert the cell list into the packet.	*/
		op_pk_nfd_set (report_pkptr, "event_results", cell_index_lptr, umts_support_int_lptr_copy_create, 
				   	   umts_support_int_lptr_destroy, op_prg_list_size (cell_index_lptr));
		
		/* Time to adjust the total size of the packet. First		*/
		/* consider the additional cells included in the report.	*/
		additional_size = (op_prg_list_size (cell_index_lptr) - 1) * (op_pk_nfd_size (report_pkptr, "event_results") - UMTSC_SIZE_MODE); 
		
		/* Compute the padding to round it to a byte boundary, and	*/
		/* set the total packet size.								*/
		current_size =  op_pk_total_size_get (report_pkptr);
		padding = (8 - ((current_size + additional_size) % 8)) % 8;
		op_pk_total_size_set (report_pkptr, current_size + additional_size + padding);
		
		/* Send the packet to GMM, which will send it to RNC like	*/
		/* any other signalling message.							*/
		op_pk_send (report_pkptr, STRM_TO_GMM);
		}
	
	/* Now check whether we need to report any event 1A (cell		*/
	/* addition).													*/
	if (active_set_count <= monitored_set_size &&  monitored_set_array [active_set_count - 1].status == UmtsC_Add)
		{
		/* Create the packet that will convey the report.			*/
		report_pkptr = op_pk_create_fmt ("umts_rrc_measurement_report");
		op_pk_nfd_set_dbl (report_pkptr, "creation_time", op_sim_time ());
	
		/* Set the message type and IMSI information for			*/
		/* identification.											*/
		op_pk_nfd_set (report_pkptr, "message_id",     UmtsC_Rrc_Measurement_Report);
		op_pk_nfd_set (report_pkptr, "measurement_id", own_imsi);
	
		/* Similarly set the event identity in the packet.			*/
		op_pk_nfd_set (report_pkptr, "event_id", UmtsC_1A);
		
		/* Create the list that will contain the IDs of the cell(s)	*/
		/* that will be added to the Active Set.					*/
		cell_index_lptr = op_prg_list_create ();
	
		/* Loop over the Monitored Set to determine the cells to be	*/
		/* added. Start from the top of the set.					*/
		for (i = active_set_count - 1; i < monitored_set_size && monitored_set_array [i].status == UmtsC_Add; i++)
			{
			/* We are reporting event 1A for the current cell.		*/
			/* Print a debug statement if enabled.					*/
			if (trace_active)
				{
				sprintf (odb_message, "Reporting Event 1A (addition of the cell to the Active Set) for the cell %d.",
					global_list_ues_per_node_b [monitored_set_array [i].cell_index].cell_ID);
				op_prg_odb_print_minor (odb_message, OPC_NIL);
				}

			/* Add the index of the cell to the list of the cells	*/
			/* to be added.											*/
			umts_support_integer_list_insert (cell_index_lptr, monitored_set_array [i].cell_index, OPC_LISTPOS_TAIL);

			/* Since we are reporting the event we can reset the	*/
			/* status of the entry.									*/
			monitored_set_array [i].status = UmtsC_No_Event;
			}
		
		/* We are ready to insert the cell list into the packet.	*/
		op_pk_nfd_set (report_pkptr, "event_results", cell_index_lptr, umts_support_int_lptr_copy_create, 
				   	   umts_support_int_lptr_destroy, op_prg_list_size (cell_index_lptr));
		
		/* Time to adjust the total size of the packet. First		*/
		/* consider the additional cells included in the report.	*/
		additional_size = (op_prg_list_size (cell_index_lptr) - 1) * (op_pk_nfd_size (report_pkptr, "event_results") - UMTSC_SIZE_MODE); 
		
		/* Compute the padding to round it to a byte boundary, and	*/
		/* set the total packet size.								*/
		current_size = op_pk_total_size_get (report_pkptr);
		padding = (8 - ((current_size + additional_size) % 8)) % 8;
		op_pk_total_size_set (report_pkptr, current_size + additional_size + padding);
		
		/* Send the packet to GMM, which will send it to RNC like	*/
		/* any other signalling message.							*/
		op_pk_send (report_pkptr, STRM_TO_GMM);
		}
	
	FOUT;
	}

static double
umts_layer1_mgr_distance_compute (double loc1_x_pos, double loc1_y_pos, double loc1_z_pos, 
								 double loc2_x_pos, double loc2_y_pos, double loc2_z_pos)
	{
	double		delta_x_sqr, delta_y_sqr, delta_z_sqr;
	
	/** This function returns the distance in meters between two	**/
	/** locations whose Cartesian coordiantes are provided as the	**/
	/** input parameters of the function.							**/
	FIN (umts_layer1_mgr_distance_compute (loc1_x_pos, loc1_y_pos, loc1_z_pos, loc2_x_pos, loc2_y_pos, loc2_z_pos));
	
	/* Compute the distance between location 1 and location 2.		*/
	/* Location information is kept in Cartesian coordinates.		*/
	delta_x_sqr = (loc1_x_pos - loc2_x_pos) * (loc1_x_pos - loc2_x_pos);
	delta_y_sqr = (loc1_y_pos - loc2_y_pos) * (loc1_y_pos - loc2_y_pos);
	delta_z_sqr = (loc1_z_pos - loc2_z_pos) * (loc1_z_pos - loc2_z_pos);
	FRET (sqrt (delta_x_sqr + delta_y_sqr + delta_z_sqr));
	}


static double
umts_layer1_mgr_speed_compute (double old_x_pos, double old_y_pos, double old_z_pos, 
							   double new_x_pos, double new_y_pos, double new_z_pos, double starting_time)
	{
	double		delta_d;
	double		speed;
	
	/** This function returns the ground speed (in meters/sec) of	**/
	/** the object whose old and new locations are provided as		**/
	/** parameters in Cartesian coordinates. The time when the		**/
	/** object has left the old location is also given as a			**/
	/** parameter, and the arrival time to the new location is		**/
	/** assumed as the current time.								**/
	FIN (umts_layer1_mgr_speed_compute (old_x_pos, old_y_pos, old_z_pos, new_x_pos, new_y_pos, new_z_pos, starting_time));
	
	/* Compute the distance between the old and new locations.		*/
	delta_d = umts_layer1_mgr_distance_compute (old_x_pos, old_y_pos, old_z_pos, new_x_pos, new_y_pos, new_z_pos);
	
	/* Compute and return the speed in meters/sec.					*/
	speed = delta_d / (op_sim_time () - starting_time);
	
	/* Return the computed speed value.								*/
	FRET (speed);
	}


static void
umts_layer1_mgr_cn_count_compute ()
	{
	List*	disc_proc_record_lptr;
	
	/** This function computes the total number of Core Network 	**/
	/** nodes in the network. This is needed for the 2-d array of   **/
	/** cell_index_stat_index_map. 									**/
	FIN (umts_layer1_mgr_cn_count_compute ());

	if (!total_cn_count)
		{
		disc_proc_record_lptr = op_prg_list_create ();

		oms_pr_process_discover (OPC_OBJID_INVALID, disc_proc_record_lptr,
			 "umts_protocol"  , OMSC_PR_STRING       , "cn",
			 OPC_NIL);

		total_cn_count = op_prg_list_size (disc_proc_record_lptr);
		op_prg_mem_free (disc_proc_record_lptr);
		}
	
	FOUT;
	}


static void
umts_layer1_mgr_cell_index_stat_index_map_init ()
	{
	int		cn, cell;
	
	/** This function allocates and initializes (to -1) the array	**/
	/** cell_index_stat_index_map. Also allocates and initializes	**/
	/** the array that keeps track of CN ID (this array works as	**/
	/** CN ID index -- needed as CN ID do not have to be continuous.**/
	FIN (umts_layer1_mgr_cell_index_stat_index_map_init ());
	
	if (cell_index_stat_index_mapping_done)
		FOUT;
	
	/* ALlocate memory for cell_index_stat_index_map 	*/
	cell_index_stat_index_map = (int**) op_prg_mem_alloc (total_cn_count * sizeof (int*));
	for (cn = 0; cn < total_cn_count; cn++)
		{
		cell_index_stat_index_map [cn]    = (int*) op_prg_mem_alloc (global_cell_count * sizeof (int));
		}

	/* Initialize all entries in the above array to -1	*/
	for (cn = 0; cn < total_cn_count; cn++)
		{
		for (cell = 0; cell < global_cell_count; cell++)
			cell_index_stat_index_map [cn][cell] = -1;
		}
	
	/* Also allocate the cn_id_array here, and 			*/
	/* initilize all elements to -1.			  		*/
	cn_id_array = (int*) op_prg_mem_alloc (total_cn_count * sizeof (int));
	for (cn = 0; cn < total_cn_count; cn++)
		cn_id_array [cn] = -1;
	
	/* Allocate memory for the array that keeps track	*/
	/* of the number of cells connected to each CN.		*/
	num_cells_per_cn = (int *) op_prg_mem_alloc (total_cn_count * sizeof (int));
	for (cn = 0; cn < total_cn_count; cn++)
		num_cells_per_cn [cn] = 0;
	
	FOUT;
	}


static void
umts_layer1_mgr_stat_index_assign ()
	{
	int			cell, cn, i;
	int			stat_index = 0;
	int     	cell_index = 0;
	int			cell_id;
   	double 		dbl_cell_id_index = 0.0;
	Boolean		map_init_this_cn_done = OPC_FALSE;
	List*		discovered_proc_record_lptr = OPC_NIL;
	OmsT_Pr_Handle 	process_record_handle;
	
	/** This function assigns stat indices for the cells that a		**/
	/** UE can talk with (for its IP network i.e. same CN ID).		**/
	/** The cell_index_stat_index_map is looked up when writing 	**/
	/** the stat for pilot channel power for cells for this UE. 	**/
    /** This needs to be done only once for every CN.				**/
	FIN (umts_layer1_mgr_stat_index_assign ());
	
	/* Loop through all the cells that this UE can talk	to	*/
	/* and assign stat indices for those cells only.		*/
	
	/* First find the CN ID index and save that away.		*/
	for (cn = 0; cn < total_cn_count; cn++)
		{
		if (cn_id_array [cn] == -1)
			{
			cn_id_array [cn] = cn_id;
			cn_index = cn;
			map_init_this_cn_done = OPC_FALSE;
			break;
			}
		else if (cn_id_array [cn] == cn_id)
			{
			cn_index = cn;
			map_init_this_cn_done = OPC_TRUE;
			break;
			}
		}
	
	if (map_init_this_cn_done)
		{
		cell_index_stat_index_mapping_done = OPC_TRUE;
		FOUT;
		}
	
	for (cell = 0; cell < global_cell_count; cell++)
		{
		for (i = 0; i < global_list_ues_per_node_b [cell].cn_ID_count; i++)
			{
			if (global_list_ues_per_node_b [cell].cn_ID [i] == cn_id)
				{
				/* This cell is in the same IP network with this CN.	*/
				/* We will increment the number of cells for this CN.	*/
				num_cells_per_cn [cn_index] = num_cells_per_cn [cn_index] + 1;
			
				/* We are in the same IP network with this Node-B.		*/
				/* Set the stat indices for these cells.				*/
			
				cell_id = global_list_ues_per_node_b [cell].cell_ID;
			
				/* Get the cell_index for the above using oms process	*/
				/* discovery.										 	*/
				discovered_proc_record_lptr = op_prg_list_create ();
				oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
					"umts_protocol",	OMSC_PR_STRING,		"node_b",
					"cell_id",			OMSC_PR_NUMBER,		(double)cell_id,
					OPC_NIL);
	
				/* Retrieve the first process record -- there should 	*/
				/* only be 1.											*/

				process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, 0);
		
				/* Obtain the advertised node-b objid and cell id index.	*/
				oms_pr_attr_get (process_record_handle, "cell_id_index",	OMSC_PR_NUMBER,	&dbl_cell_id_index);	
				cell_index = (int)dbl_cell_id_index;
		
				cell_index_stat_index_map [cn_index][cell_index] = stat_index;
				
				stat_index++;
			
				op_prg_mem_free (discovered_proc_record_lptr);
				}
			}
		}

    cell_index_stat_index_mapping_done = OPC_TRUE;
	FOUT;
	}


static void
umts_layer1_mgr_pilot_ch_power_stat_write (int cell_index, double db_power)
	{
	FIN (umts_layer1_mgr_pilot_ch_power_stat_write (int, double));

	/* Get the stat index by looking up cell_index_stat_index_map.	*/
   	Oms_Dim_Stat_Write (stat_pilot_channel_power [cell_index_stat_index_map [cn_index][cell_index]], db_power);
	
	FOUT;
	}


static void
umts_layer1_mgr_sets_print (void)
	{
	int			i;
	
	/** This function is called within the diagnostic block and		**/
	/** used the display the Active and Monitored Sets at the		**/
	/** current simulation time.									**/
   	FIN (umts_layer1_mgr_active_set_print ());

	/* First check whether these sets have be created and			*/
	/* initialized.													*/
	if (active_set_count == 0)
		{
		/* Indicate that the tables are not created yet.			*/
		printf ("\n\t\t*************************************************************************\n");
		printf ("\t\tNOTE: The active and monitored sets on this node are not initialized yet.\n");
		printf ("\t\t*************************************************************************");
		}
	else
		{
		/* Print the header for Active Set display.					*/
		printf ("\n\t\t\tNode-B's Currently in Active Set (Max size: %d)\n", active_set_size);
		printf ("\t\t\t**********************************************\n\n");
		printf ("\t\t\t\tCell ID    Internal    Measured   \n");
		printf ("\t\t\t\t          Cell Index     Ec/No    \n");
		printf ("\t\t\t\t-------   ----------   ---------  \n");
		
		/* Loop over the active set and print the entries.			*/
		for (i = 0; i < active_set_count; i++)
			printf ("\t\t\t\t %3d        %3d        %6f     \n", 
				global_list_ues_per_node_b [active_set_array [i].cell_index].cell_ID,
				active_set_array [i].cell_index, active_set_array [i].ec_no);
		
		/* Check for special case.									*/
		if (monitored_set_size == 0)
			{
			printf ("\n\n\n\t\t*************************************************************************\n");
			printf ("\t\tNOTE: The monitored set on this node is empty. Therefore this node\n");
			printf ("\t\t      doesn't perform any CPICH measurements and measurement reporting.\n");
			printf ("\t\t*************************************************************************");
			}
		else
			{
			/* Now print the header for Monitored Set display.	   	*/
			printf ("\n\n\n\t\t\t\tNode-B's Currently in Monitored Set\n");
			printf ("\t\t\t\t***********************************\n\n");
			printf ("\t\t\t\tCell ID    Internal    Measured   \n");
			printf ("\t\t\t\t          Cell Index     Ec/No    \n");
			printf ("\t\t\t\t-------   ----------   ---------  \n");
		
			/* Loop over the monitored set and print the entries.	*/
			for (i = active_set_count - 1; i < monitored_set_size; i++)
				printf ("\t\t\t\t %3d        %3d        %6f     \n", 
					global_list_ues_per_node_b [monitored_set_array [i].cell_index].cell_ID,
					monitored_set_array [i].cell_index, monitored_set_array [i].ec_no);
			}
		}
 
	/* Print some empty lines at the end.							*/
	printf ("\n\n\n");

    FOUT;
	}

static void
umts_layer1_mgr_sim_end (const char* msg1, const char* msg2, const char* msg3)
	{
	
	/** Terminates the simulation with the provided error message.	**/
	FIN (umts_cn_sim_end (msg1, msg2, msg3));

	op_sim_end ("Error in Layer-1 Manager process model:", msg1, msg2, msg3);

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
	void umts_layer1_mgr (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_umts_layer1_mgr_init (int * init_block_ptr);
	void _op_umts_layer1_mgr_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_umts_layer1_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_umts_layer1_mgr_alloc (VosT_Obtype, int);
	void _op_umts_layer1_mgr_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
umts_layer1_mgr (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (umts_layer1_mgr ());

		{
		/* Temporary Variables */
		/* First used in INIT state.			*/
		char							proc_model_name [128];
		int								own_type;
		double							lat, lng, alt;
		
		/* First used in SILENT state.			*/
		List*							disc_proc_record_lptr;
		OmsT_Pr_Handle	   				proc_record_hdl;
		Objid							gmm_module_id;
		double							delta_d;
		double							current_time;
		char							odb_message1 [256];
		char							odb_message2 [256];
		UmtsT_Measure_Report_Criteria*	report_criteria_ptr;								
		char							node_b_name [256];
		
		/* First used in ACTIVE state.			*/
		Boolean							ltrace_active;
		int								intrpt_type;
		
		/* First used in LOCATION_UPDATE state.	*/
		double							new_x_pos, new_y_pos, new_z_pos;
		double							delta_t;
		double							ground_speed;
		
		/* First used in TABLE_UPDATE state.	*/
		int								cell_index;
		Objid							node_b_objid;
		double							nb_lat, nb_long, nb_alt;
		double							nb_x_pos, nb_y_pos, nb_z_pos;
		double							distance;
		int								repeater_index;
		double							repeater_lat, repeater_long, repeater_alt;
		double							repeater_x_pos, repeater_y_pos, repeater_z_pos;
		
		/* First used in the SET_UPDATE state.	*/
		int								i;
		
		/* First used in the SET_CONFIG state.	*/
		UmtsT_Gmm_L1mgr_Remote_Code		code_event_type;
		int								new_cell_index;
		int								rem_cell_index;
		Boolean							sort_needed;
		int								rep_cell_index;
		int                             cell_i;
		char                            cell_name_buf [128];
		int                            cell_id;
		/* End of Temporary Variables */


		FSM_ENTER ("umts_layer1_mgr")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "INIT", "umts_layer1_mgr [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [INIT enter execs]", state0_enter_exec)
				{
				/* Obtain the IDs of the module and node objects in which	*/
				/* we execute.												*/
				self_id = op_id_self ();
				node_id = op_topo_parent (self_id);
				
				op_ima_obj_attr_get (node_id, "name", &ue_name);
				
				/* Obtain the CN ID information for this UE.				*/
				op_ima_obj_attr_get (node_id, "UE Serving SGSN ID", &cn_id);
				
				/* Get the current state of the UE in its cell.				*/
				op_ima_obj_attr_get (node_id, "UMTS UE Cell State", &cell_state);
				
				/* Initialize cn_count to 0									*/
				total_cn_count = 0;
				
				/* Register this process in the model wide process registry.*/
				op_ima_obj_attr_get (self_id, "process model", proc_model_name);
				own_process_record_hdl = (OmsT_Pr_Handle) oms_pr_process_register (node_id, self_id, op_pro_self (), proc_model_name);
				
				/* Advertise the attributes in the process registery that	*/
				/* will be queried by the neighbor modules.					*/
				oms_pr_attr_set (own_process_record_hdl,
					"node objid",			OMSC_PR_OBJID,			node_id,
					"umts_protocol",		OMSC_PR_STRING,			"layer1_mgr",
					"module id",   			OMSC_PR_OBJID,			self_id,
					OPC_NIL);
				
				/* Reset the state variables that will not be immediately	*/
				/* initialized.												*/
				active_set_count   = 0;
				monitored_set_size = 0;
				
				/* Set the flag that indicates whether the simulation is	*/
				/* running in debug mode.									*/
				debug_mode = op_sim_debug (); 
				
				/* Schedule a self interrupt to complete initialization.	*/
				op_intrpt_schedule_self (op_sim_time (), INIT_END);
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"umts_layer1_mgr")


			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "INIT", "umts_layer1_mgr [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [INIT exit execs]", state0_exit_exec)
				{
				/* Determine whether we are in a fixed node or mobile node.	*/
				own_type = op_id_to_type (node_id);
				if (own_type == OPC_OBJTYPE_NDMOB)
					{
					/* We are a mobile node. Store our initial location		*/
					/* into the related state variables. We focus only on	*/
					/* our Cartesian coordinates.							*/
					op_ima_obj_pos_get (node_id, &lat, &lng, &alt, &x_pos, &y_pos, &z_pos);
					
					/* Obtain the distance threshold in meters for table	*/
					/* updates, which is a simulation attribute.			*/
					if (op_ima_sim_attr_exists ("UMTS UE Mobility Distance Threshold") == OPC_TRUE)
						{
						op_ima_sim_attr_get (OPC_IMA_DOUBLE, "UMTS UE Mobility Distance Threshold", &update_threshold);
						}
					else
						{
						/* The simulation attribute is not available. Use	*/
						/* the default value.								*/
						update_threshold = 5.0;
						}
					}
					
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (INIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [INIT trans conditions]", state0_trans_conds)
			FSM_INIT_COND (FIXED_NODE)
			FSM_TEST_COND (MOBILE_NODE)
			FSM_TEST_LOGIC ("INIT")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "FIXED_NODE", "", "INIT", "FIXED", "tr_0", "umts_layer1_mgr [INIT -> FIXED : FIXED_NODE / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "MOBILE_NODE", "", "INIT", "SILENT", "tr_1", "umts_layer1_mgr [INIT -> SILENT : MOBILE_NODE / ]")
				}
				/*---------------------------------------------------------*/



			/** state (FIXED) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "FIXED", state1_enter_exec, "umts_layer1_mgr [FIXED enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"umts_layer1_mgr")


			/** state (FIXED) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "FIXED", "umts_layer1_mgr [FIXED exit execs]")


			/** state (FIXED) transition processing **/
			FSM_TRANSIT_MISSING ("FIXED")
				/*---------------------------------------------------------*/



			/** state (SILENT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "SILENT", state2_enter_exec, "umts_layer1_mgr [SILENT enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"umts_layer1_mgr")


			/** state (SILENT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "SILENT", "umts_layer1_mgr [SILENT exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [SILENT exit execs]", state2_exit_exec)
				{
				/* We are interrupted to move to the ACTIVE state. First	*/
				/* determine the distance change to decide whether we need	*/
				/* to update the global pipeline tables or not.				*/
				
				/* The code of the interrupt is the index of our UE in the	*/
				/* global UE IMSI pool. Obtain this information for later	*/
				/* use.														*/
				own_ue_index = op_intrpt_code () & UMTSC_REMOTE_CODE_INFO_MASK;
				
				/* The UE's IMSI was finalized by this time. Retrieve this	*/
				/* information as well using process registery.				*/
				disc_proc_record_lptr = op_prg_list_create ();
				oms_pr_process_discover (OPC_OBJID_INVALID, disc_proc_record_lptr,
										 "node objid"     , OMSC_PR_OBJID        , node_id,
										 "umts_protocol"  , OMSC_PR_STRING       , "gmm",
										 OPC_NIL);
				
				/* Retrieve the process record.								*/
				proc_record_hdl = (OmsT_Pr_Handle) op_prg_list_remove (disc_proc_record_lptr, OPC_LISTPOS_HEAD);
				
				/* From process record, get the object ID of the GMM, using	*/
				/* which get the IMSI of the UE.							*/
				oms_pr_attr_get (proc_record_hdl, "module id", OMSC_PR_OBJID, &gmm_module_id);
				op_ima_obj_attr_get (gmm_module_id, "IMSI", &own_imsi);
				
				/* Similarly get a handle to the measurement reporting		*/
				/* criteria information, which is placed into process		*/
				/* registery by GMM module.									*/
				oms_pr_attr_get (proc_record_hdl, "measure report criteria", OMSC_PR_POINTER, &report_criteria_ptr);
				
				/* Using this handle populate the state variables that		*/
				/* will be used for cell evaluation and event reporting.	*/
				active_set_size = report_criteria_ptr->max_active_set_count;
				soft_supported  = report_criteria_ptr->soft_handover_support;
				md_threshold    = report_criteria_ptr->macro_diversity_threshold;
				md_hysteresis   = report_criteria_ptr->macro_diversity_hysteresis;
				rep_hysteresis  = report_criteria_ptr->replacement_hysteresis;
				
				/* Free the memory since we are the only one who would read	*/
				/* this information.										*/
				op_prg_mem_free (report_criteria_ptr);
				
				/* Destroy the temporary list.								*/
				op_prg_mem_free (disc_proc_record_lptr);
				
				/* Get the handles to GMM statistics which we will also		*/
				/* update when necessary.									*/
				oms_pr_attr_get (proc_record_hdl, "cell add stat handle", OMSC_PR_POINTER, &active_set_add_shptr);
				oms_pr_attr_get (proc_record_hdl, "cell rem stat handle", OMSC_PR_POINTER, &active_set_remove_shptr);
				
				/* Get our current location.								*/
				op_ima_obj_pos_get (node_id, &lat, &lng, &alt, &cur_x_pos, &cur_y_pos, &cur_z_pos);
				
				/* Compute the distance change.								*/
				delta_d = umts_layer1_mgr_distance_compute (x_pos, y_pos, z_pos, cur_x_pos, cur_y_pos, cur_z_pos);
				
				/* Store the current time in local variable for quick		*/
				/* access.													*/
				current_time = op_sim_time ();
				
				/* Update the time for the last location update.			*/
				location_update_time = current_time;
				
				/* When we are just moving into the ACTIVE state, we always	*/
				/* make the next location check as soon as possible.		*/
				op_intrpt_schedule_self (location_update_time + MIN_LOC_UPDATE_PERIOD, LOCATION_UPDATE);
					
				/* Initialize the arrays for active and monitored sets.		*/
				umts_layer1_mgr_sets_create_init ();
				
				/* Get the CN count. We need to initialize the cell index	*/
				/* to stat index mapping. This is done on a per-CN basis.	*/
				umts_layer1_mgr_cn_count_compute ();
				umts_layer1_mgr_cell_index_stat_index_map_init ();
				
				/* Assign stat indices for pilot channel Ec/No.				*/
				umts_layer1_mgr_stat_index_assign ();
				
				monitored_plus_active_set_size = monitored_set_size + active_set_count;
				
				/* Register the stat for tracking the pilot channel power.	*/
				stat_pilot_channel_power = (OmsT_Dim_Stat_Handle *) op_prg_mem_alloc (sizeof (OmsT_Dim_Stat_Handle) * num_cells_per_cn [cn_index]);
				
				for (cell_i = 0; cell_i < monitored_plus_active_set_size; cell_i++)
					{
					if (cell_i < active_set_count)
						cell_id = active_set_array [cell_i].cell_index;
					else 
						cell_id = monitored_set_array [cell_i - active_set_count].cell_index;
					
					op_ima_obj_attr_get (global_node_b_objid_array [cell_id], "name", node_b_name);
					sprintf (cell_name_buf, "Cell ID: %d (%s)", cell_id, node_b_name);
					
					stat_pilot_channel_power [cell_index_stat_index_map [cn_index][cell_id]] = Oms_Dim_Stat_Reg (self_id, "UMTS Handover", 
						"Pilot Channel Ec/No (Per cell) (dB)", cell_name_buf, OPC_STAT_LOCAL);			 
					Oms_Dim_Stat_Annotate (stat_pilot_channel_power [cell_index_stat_index_map [cn_index][cell_id]], cell_name_buf);
					}
				
				
				/* Register the stat for tracking the pilot channel power for the active set only.	*/
				stat_pilot_channel_active_set_power = (OmsT_Dim_Stat_Handle *) op_prg_mem_alloc (sizeof (OmsT_Dim_Stat_Handle) * active_set_size);
				stat_highest_power_active_set_cell_id = (OmsT_Dim_Stat_Handle *) op_prg_mem_alloc (sizeof (OmsT_Dim_Stat_Handle) * active_set_size);
				
				for (i = 0; i < active_set_size; i++)
					{
					sprintf (cell_name_buf, "Active Set %d", i + 1);
						
					stat_pilot_channel_active_set_power [i] = Oms_Dim_Stat_Reg (self_id, "UMTS Handover", "Pilot Channel Ec/No (Active Set) (db)",
						cell_name_buf, OPC_STAT_LOCAL);	
					Oms_Dim_Stat_Annotate (stat_pilot_channel_active_set_power [i], cell_name_buf);	
					
					stat_highest_power_active_set_cell_id [i] = Oms_Dim_Stat_Reg (self_id, "UMTS Handover", "Cell ID for Active Set",
						cell_name_buf, OPC_STAT_LOCAL);
					Oms_Dim_Stat_Annotate (stat_highest_power_active_set_cell_id [i], cell_name_buf);	
					}
				
				/* Record the cell ID of the Node-B to which we are			*/
				/* attached initially.										*/
				op_stat_write (*active_set_add_shptr, (double) global_list_ues_per_node_b [active_set_array [0].cell_index].cell_ID);
				
				/* If enabled, print a debug statement indicating the		*/
				/* initialization of the active and monitored sets. Also	*/
				/* set the value of the ltrace flag for later use.			*/
				if (debug_mode && (op_prg_odb_ltrace_active ("umts") || op_prg_odb_ltrace_active ("umts_layer1_mgr")))
					{
					sprintf (odb_message1, "The cell ID of Node-B that is initially in the Active Set: %d", 
							 global_list_ues_per_node_b [active_set_array [0].cell_index].cell_ID);
					sprintf (odb_message2, "The number of Node-B that are currently in the Monitored Set: %d", monitored_set_size);
					op_prg_odb_print_minor ("UMTS Active and Monitored Node-B sets on this node have been created and initialized.",
											odb_message1, odb_message2,
											"Please execute the diagnostic block for more details on these sets.\n", OPC_NIL);
					ltrace_active = OPC_TRUE;	
					}
				else
					ltrace_active = OPC_FALSE;
				
				/* Check for any events that needs to be reported from		*/
				/* initial tables, and report them if detected.				*/
				if (umts_layer1_mgr_handover_events_check () == OPC_TRUE)
					umts_layer1_mgr_measurement_report_send (ltrace_active);
				
				/* Set the last Ec/No update and Node-B evaluation time to	*/
				/* the current time.										*/
				node_b_eval_time = current_time;
				
				/* If we are going to start with a table update because the	*/
				/* sorrounding UE has moved during the period from the		*/
				/* start of the simulation to current moment when we are	*/
				/* activated (i.e. the UE has got attached to the CN node),	*/
				/* then initialize the local variables that will be used in	*/
				/* the TABLE_UPDATE state.									*/
				if (TABLE_UPDATE_REQ)
					{
					new_x_pos = cur_x_pos;
					new_y_pos = cur_y_pos;
					new_z_pos = cur_z_pos;
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (SILENT) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [SILENT trans conditions]", state2_trans_conds)
			FSM_INIT_COND (TABLE_UPDATE_REQ)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("SILENT")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "TABLE_UPDATE_REQ", "", "SILENT", "TABLE_UPDATE", "tr_4", "umts_layer1_mgr [SILENT -> TABLE_UPDATE : TABLE_UPDATE_REQ / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "default", "", "SILENT", "ACTIVE", "tr_3", "umts_layer1_mgr [SILENT -> ACTIVE : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ACTIVE) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "ACTIVE", state3_enter_exec, "umts_layer1_mgr [ACTIVE enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"umts_layer1_mgr")


			/** state (ACTIVE) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "ACTIVE", "umts_layer1_mgr [ACTIVE exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [ACTIVE exit execs]", state3_exit_exec)
				{
				/* Update ODB ltrace status for the current invocation.		*/
				if (debug_mode && (op_prg_odb_ltrace_active ("umts") || op_prg_odb_ltrace_active ("umts_layer1_mgr")))
					ltrace_active = OPC_TRUE;
				else
					ltrace_active = OPC_FALSE;
				
				/* Store interrupt type information to be used in the state	*/
				/* transitions.												*/
				intrpt_type = op_intrpt_type ();
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (ACTIVE) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [ACTIVE trans conditions]", state3_trans_conds)
			FSM_INIT_COND (LOCATION_UPDATE_REQ)
			FSM_TEST_COND (SET_RECONFIG_REQ)
			FSM_TEST_LOGIC ("ACTIVE")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "LOCATION_UPDATE_REQ", "", "ACTIVE", "LOCATION_UPDATE", "tr_6", "umts_layer1_mgr [ACTIVE -> LOCATION_UPDATE : LOCATION_UPDATE_REQ / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "SET_RECONFIG_REQ", "", "ACTIVE", "SET_CONFIG", "tr_20", "umts_layer1_mgr [ACTIVE -> SET_CONFIG : SET_RECONFIG_REQ / ]")
				}
				/*---------------------------------------------------------*/



			/** state (LOCATION_UPDATE) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "LOCATION_UPDATE", state4_enter_exec, "umts_layer1_mgr [LOCATION_UPDATE enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [LOCATION_UPDATE enter execs]", state4_enter_exec)
				{
				/* We received a self interrupt that indicates that we need	*/
				/* to check our new location, since it is likely that we	*/
				/* have moved a distance that is more than the distance		*/
				/* threshold to update the pipeline stage tables.			*/
				
				/* Get our current location.								*/
				op_ima_obj_pos_get (node_id, &lat, &lng, &alt, &new_x_pos, &new_y_pos, &new_z_pos);
				
				/* Compute our ground speed which we are going to use to	*/
				/* estimate the simulation time when we will exceed the		*/
				/* distance threshold again.								*/
				ground_speed = umts_layer1_mgr_speed_compute (cur_x_pos, cur_y_pos, cur_z_pos,
															  new_x_pos, new_y_pos, new_z_pos, location_update_time);
				
				/* Store the current time in local variable for quick		*/
				/* access.													*/
				current_time = op_sim_time ();
				
				/* Update the state variables that indicate the last		*/
				/* location check and its time.								*/
				cur_x_pos = new_x_pos;
				cur_y_pos = new_y_pos;
				cur_z_pos = new_z_pos;
				location_update_time = current_time;
				
				/* Estimate the time for the next table update based on our	*/
				/* current speed. Adjust it so that when the self interrupt	*/
				/* is delivered, we don't miss it because of a precision	*/
				/* error. Also check for the special case where we are not	*/
				/* moving at all.											*/
				if (ground_speed == 0.0)
					{
					/* Even though we are not moving right now, we still	*/
					/* need to wake up and check our new location, since we	*/
					/* can start moving anytime.							*/
					delta_t = MAX_LOC_UPDATE_PERIOD;
					}
				else
					{
					delta_t = update_threshold / ground_speed + UMTSC_PRECISION_RECOVERY;
					}
				
				/* Make sure that the next location check will not happen	*/
				/* too soon or too late.									*/
				if (delta_t < MIN_LOC_UPDATE_PERIOD)
					{
					delta_t = MIN_LOC_UPDATE_PERIOD;
					}
				else if (delta_t > MAX_LOC_UPDATE_PERIOD)
					{
					delta_t = MAX_LOC_UPDATE_PERIOD;
					}
				
				/* Schedule the self interrupt for the next estimated table	*/
				/* update.													*/
				op_intrpt_schedule_self (location_update_time + delta_t, LOCATION_UPDATE);
				
				/* Compute the distance change since the last time we		*/
				/* updated the radio interface tables.						*/
				delta_d = umts_layer1_mgr_distance_compute (x_pos, y_pos, z_pos, new_x_pos, new_y_pos, new_z_pos);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (LOCATION_UPDATE) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "LOCATION_UPDATE", "umts_layer1_mgr [LOCATION_UPDATE exit execs]")


			/** state (LOCATION_UPDATE) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [LOCATION_UPDATE trans conditions]", state4_trans_conds)
			FSM_INIT_COND (!TABLE_UPDATE_REQ && SET_UPDATE_REQ)
			FSM_TEST_COND (TABLE_UPDATE_REQ)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("LOCATION_UPDATE")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 6, state6_enter_exec, ;, "!TABLE_UPDATE_REQ && SET_UPDATE_REQ", "", "LOCATION_UPDATE", "SET_UPDATE", "tr_12", "umts_layer1_mgr [LOCATION_UPDATE -> SET_UPDATE : !TABLE_UPDATE_REQ && SET_UPDATE_REQ / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "TABLE_UPDATE_REQ", "", "LOCATION_UPDATE", "TABLE_UPDATE", "tr_14", "umts_layer1_mgr [LOCATION_UPDATE -> TABLE_UPDATE : TABLE_UPDATE_REQ / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "default", "", "LOCATION_UPDATE", "ACTIVE", "tr_9", "umts_layer1_mgr [LOCATION_UPDATE -> ACTIVE : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (TABLE_UPDATE) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "TABLE_UPDATE", state5_enter_exec, "umts_layer1_mgr [TABLE_UPDATE enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [TABLE_UPDATE enter execs]", state5_enter_exec)
				{
				/* Our arrival to this state indicates that the surrounding	*/
				/* UE node has moved more than the distance threshold since	*/
				/* we updated the tables that are used for radio interface	*/
				/* computation, for this UE. Therefore, again we need to	*/
				/* update the rows/columns of the tables that belong to		*/
				/* this UE and computed based on also the UE's distance to	*/
				/* the Node-B of interest.									*/ 
				
				/* First update the related state variables with new		*/
				/* location information.									*/
				x_pos = new_x_pos;
				y_pos = new_y_pos;
				z_pos = new_z_pos;
				
				/* Go over the list of the Cells in the network, since		*/
				/* our distance to all of them has changed.					*/
				for (cell_index = 0; cell_index < global_cell_count; cell_index++)
					{
					
					/* Retrieve the object ID of the Node-B from global		*/
					/* array.												*/
					node_b_objid = global_node_b_objid_array [cell_index];
					
					/* Obtain Node-B's position.				   			*/
					op_ima_obj_pos_get (node_b_objid, &nb_lat, &nb_long, &nb_alt, &nb_x_pos, &nb_y_pos, &nb_z_pos);
					
					/* Compute our distance with the current Node-B.		*/
					distance = umts_layer1_mgr_distance_compute (x_pos, y_pos, z_pos, nb_x_pos, nb_y_pos, nb_z_pos);
					
					/* Update the table entries that store propagation		*/
					/* distance.											*/
					global_uplink_connection->prop_dist[own_ue_index][cell_index]   = distance;
					global_downlink_connection->prop_dist[cell_index][own_ue_index] = distance;
					
					if (global_pathloss_mode == UmtsC_Pathloss_Dist_Based || global_pathloss_mode == UmtsC_Pathloss_Dummypacket_Based)
						{
						/* Based on our new distance to the current Node-B		*/
						/* update the path-loss values in the tables for both	*/
						/* directions.											*/
						umts_support_pathloss_update (cell_index, own_ue_index, nb_alt, alt, distance, UmtsC_Downlink);
						umts_support_pathloss_update (cell_index, own_ue_index, nb_alt, alt, distance, UmtsC_Uplink);
						}
					
					else {	
						/* Path loss values are read from the path loss data files	*/
						umts_support_pathloss_from_datafile_update (cell_index, own_ue_index, lng, lat, UmtsC_Downlink);
						umts_support_pathloss_from_datafile_update (cell_index, own_ue_index, lng, lat, UmtsC_Uplink);		
						}
					
					/* Similarly compute the new transmitter and receiver	*/
					/* antenna gain values with the current Node-B.			*/
					umts_support_node_b_gain_update (cell_index, nb_x_pos, nb_y_pos, nb_z_pos, own_ue_index, x_pos, y_pos, z_pos); 
					umts_support_ue_gain_update     (cell_index, nb_lat, nb_long, nb_alt, own_ue_index, lat, lng, alt); 
					}
				
				/* Also go over the list of the repeaters in the network	*/
				/* and update connection and gain information with them.	*/
				if (global_repeater_count > 0)
					{
					for (repeater_index = 0; repeater_index < global_repeater_count; repeater_index++)
						{
						/* Obtain repeater's position.				   			*/
						op_ima_obj_pos_get (global_repeater_info[repeater_index].repeater_node_objid, 
							&repeater_lat, &repeater_long, &repeater_alt, 
							&repeater_x_pos, &repeater_y_pos, &repeater_z_pos);
					
						/* Compute our distance with the current repeater.		*/
						distance = umts_layer1_mgr_distance_compute (x_pos, y_pos, z_pos, repeater_x_pos, repeater_y_pos, repeater_z_pos);
					
						/* Update the table entries that store propagation		*/
						/* distance.											*/
						global_repeater_to_ue_connection->prop_dist[repeater_index][own_ue_index] = distance;
						global_ue_to_repeater_connection->prop_dist[own_ue_index][repeater_index] = distance;
					
						if (global_pathloss_mode == UmtsC_Pathloss_Dist_Based || global_pathloss_mode == UmtsC_Pathloss_Dummypacket_Based)
							{
							/* Based on our new distance to the current repeater	*/
							/* update the path-loss values in the tables for both	*/
							/* directions.											*/
							umts_support_repeater_ue_pathloss_update (repeater_index, own_ue_index, repeater_alt, alt, distance);
							}
						else 
							{	
							/* Path loss values are read from the path loss data files	*/
							/* THIS METHOD IS NOT SUPPORTED WITH REPEATERS.				*/
							}
					
						/* Similarly compute the new transmitter and receiver	*/
						/* antenna gain values with the current repeater.		*/
						umts_support_repeater_ue_gain_update (repeater_index, repeater_x_pos, repeater_y_pos, repeater_z_pos, own_ue_index, x_pos, y_pos, z_pos);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (TABLE_UPDATE) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "TABLE_UPDATE", "umts_layer1_mgr [TABLE_UPDATE exit execs]")


			/** state (TABLE_UPDATE) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [TABLE_UPDATE trans conditions]", state5_trans_conds)
			FSM_INIT_COND (SET_UPDATE_REQ)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("TABLE_UPDATE")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 6, state6_enter_exec, ;, "SET_UPDATE_REQ", "", "TABLE_UPDATE", "SET_UPDATE", "tr_18", "umts_layer1_mgr [TABLE_UPDATE -> SET_UPDATE : SET_UPDATE_REQ / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "default", "", "TABLE_UPDATE", "ACTIVE", "tr_8", "umts_layer1_mgr [TABLE_UPDATE -> ACTIVE : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (SET_UPDATE) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "SET_UPDATE", state6_enter_exec, "umts_layer1_mgr [SET_UPDATE enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [SET_UPDATE enter execs]", state6_enter_exec)
				{
				/* In this state, first we compute the current Ec/No values	*/
				/* of the pilot channels of the Node-Bs that are in our		*/
				/* Active and Monitored sets. Then we re-sort these sets	*/
				/* with the new measurements if necessary. Finally we check	*/
				/* for the conditions that may trigger the events 1A, 1B	*/
				/* and/or 1C, and send a measurement report to the RNC if	*/
				/* at least one of these events is triggered.				*/
				
				/* Start with the Active Set. Compute the new Ec/No			*/
				/* measurements of the Node-Bs in the Active Set.			*/
				for (i = 0; i < active_set_count; i++)
					active_set_array [i].ec_no = umts_layer1_mgr_node_b_ecno_compute (active_set_array [i].cell_index);
				
				/* Re-sort the Active Set using the new values.				*/
				umts_layer1_mgr_active_set_sort ();
				
				/* Similarly compute the new Ec/No measurements of the		*/
				/* Node-Bs in the Monitored Set.							*/
				for (i = active_set_count - 1; i < monitored_set_size; i++)
					monitored_set_array [i].ec_no = umts_layer1_mgr_node_b_ecno_compute (monitored_set_array [i].cell_index);
				
				/* And re-sort the Monitored Set.							*/
				umts_layer1_mgr_monitored_set_sort ();
				
				/* Check whether there is any conditions that triggers an	*/
				/* event and requires a measurement report. If yes, send	*/
				/* the report to RNC.										*/
				if (umts_layer1_mgr_handover_events_check () == OPC_TRUE)
					umts_layer1_mgr_measurement_report_send (ltrace_active);
				
				/* Update the variable for the last Node-B evaluation time.	*/
				node_b_eval_time = current_time;
				
				/* Write the Pilot Channel power stat for the active set,	*/
				/* and the stat for the corresponding cell id.				*/
				for (cell_i = 0; cell_i < active_set_count; cell_i++)
					{
					Oms_Dim_Stat_Write (stat_pilot_channel_active_set_power [cell_i], active_set_array [cell_i].ec_no);
				   	Oms_Dim_Stat_Write (stat_highest_power_active_set_cell_id [cell_i], active_set_array [cell_i].cell_index);	
					}
				
				/* Write -1 for Cell ID if									*/ 
				/* active_set_size < active_set_count						*/
				for (cell_i = active_set_count; cell_i < active_set_size; cell_i++)
					{
				   	Oms_Dim_Stat_Write (stat_highest_power_active_set_cell_id [cell_i], -1);	
					}
				
				for (cell_i = 0; cell_i < active_set_count; cell_i++)
					{
					umts_layer1_mgr_pilot_ch_power_stat_write (active_set_array [cell_i].cell_index, active_set_array [cell_i].ec_no);
					}
				
				/* If the active set count is n, then the first n-1 entries	*/
				/* in the monitored set array are not valid. The active set	*/
				/* always has atleast one element.							*/
				
				for (cell_i = active_set_count - 1; cell_i < monitored_set_size; cell_i++)
					{
					umts_layer1_mgr_pilot_ch_power_stat_write (monitored_set_array [cell_i].cell_index, monitored_set_array [cell_i].ec_no);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (SET_UPDATE) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "SET_UPDATE", "umts_layer1_mgr [SET_UPDATE exit execs]")


			/** state (SET_UPDATE) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "SET_UPDATE", "ACTIVE", "tr_16", "umts_layer1_mgr [SET_UPDATE -> ACTIVE : default / ]")
				/*---------------------------------------------------------*/



			/** state (SET_CONFIG) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "SET_CONFIG", state7_enter_exec, "umts_layer1_mgr [SET_CONFIG enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_layer1_mgr [SET_CONFIG enter execs]", state7_enter_exec)
				{
				/* Entering into this state implies that we received a		*/
				/* remote interrupt from GMM module of the surrounding UE	*/
				/* node indicating a change between the Active Set and		*/
				/* Monitored Set as a result of a handover process, which	*/
				/* has to be triggered by one of our measurement reports.	*/
				
				/* Extract the event type from the interrupt code.			*/
				code_event_type = (UmtsT_Gmm_L1mgr_Remote_Code) (op_intrpt_code () & UMTSC_REMOTE_CODE_EVENT_MASK);
				
				/* Perform the necesssary actions based on the reported		*/
				/* events.													*/
				switch (code_event_type)
					{
					case UmtsC_1A_Code:
						{
						/* This indicates addition of a new cell into the	*/
						/* Active Set from Monitored Set.					*/
				
						/* Extract the cell index of the new Node-B from	*/
						/* the interrupt code.								*/
						new_cell_index = op_intrpt_code () & UMTSC_REMOTE_CODE_INFO_MASK;
						
						/* Print a debug statement if enabled.				*/
						if (ltrace_active)
							{
							sprintf (odb_message1, "adding the cell %d into the Active Set and removing it from the Monitored Set",
								global_list_ues_per_node_b [new_cell_index].cell_ID);
							op_prg_odb_print_minor ("Upon receiving a notification from GMM module",
								odb_message1, "as a result of the current soft handover process of the surrounding UE.", OPC_NIL);
							}
				
						/* Find the location of the new active cell in the	*/
						/* current monitored set. It is very likely to be	*/
						/* the first one but not guaranteed.				*/
						for (cell_index = active_set_count - 1; cell_index < monitored_set_size && monitored_set_array [cell_index].cell_index != new_cell_index; cell_index++);
						
						/* Check for any errors.							*/
						if (cell_index == monitored_set_size)
							op_sim_end ("Error: New cell of the Active Set is not in the Monitored Set.", "", "", "");
						
						/* If the new cell is not the first cell in the		*/
						/* Monitored Set then make it the first one before	*/
						/* adding it to the Active Set.						*/
						if (cell_index != active_set_count - 1)
							{
							/* Perform the swap.							*/
							umts_layer1_mgr_set_entry_swap (monitored_set_array, active_set_count - 1, monitored_set_array, cell_index);
							
							/* Set the flag to indicate that the Monitored	*/
							/* Set needs to be re-sorted.					*/
							sort_needed = OPC_TRUE;
							}
						else
							sort_needed = OPC_FALSE;
						
						/* Move the first cell of the Monitored Set to the	*/
						/* Active Set.										*/
						op_prg_mem_copy (&(monitored_set_array [active_set_count - 1]), &(active_set_array [active_set_count]), sizeof (UmtsT_L1mgr_Cell_Context));
						
						/* Increment the cell count of the Active Set and	*/
						/* sort the set.									*/
						active_set_count++;
						umts_layer1_mgr_active_set_sort ();
						
						/* Also sort the Monitored Set if necessary.		*/
						if (sort_needed == OPC_TRUE)
							umts_layer1_mgr_monitored_set_sort ();
				
						break;
						}
				
				    case UmtsC_1B_Code:
						{
						/* This indicates removal of a cell from the Active	*/
						/* Set into the Monitored Set.						*/
				
						/* Extract the cell index of the new Node-B from	*/
						/* the interrupt code.								*/
						rem_cell_index = op_intrpt_code () & UMTSC_REMOTE_CODE_INFO_MASK;
						
						/* Print a debug statement if enabled.				*/
						if (ltrace_active)
							{
							sprintf (odb_message1, "removing the cell %d from the Active Set and adding it back to the Monitored Set",
								global_list_ues_per_node_b [rem_cell_index].cell_ID);
							op_prg_odb_print_minor ("Upon receiving a notification from GMM module",
								odb_message1, "as a result of the current soft handover process of the surrounding UE.", OPC_NIL);
							}
				
						/* Find the location of the old active cell in the	*/
						/* current active set. It is very likely to be the	*/
						/* last one but not guaranteed.						*/
						for (cell_index = active_set_count - 1; cell_index >= 0 && active_set_array [cell_index].cell_index != rem_cell_index; cell_index--);
						
						/* Check for any errors.							*/
						if (cell_index < 0)
							op_sim_end ("Error: Could not find the cell in the Active Set for removal.", "", "", "");
						
						/* If the cell to be removed from the Active Set is	*/
						/* not the last cell in the set, then make it the	*/
						/* last one before removing it.						*/
						if (cell_index != active_set_count - 1)
							{
							/* Perform the swap.							*/
							umts_layer1_mgr_set_entry_swap (active_set_array, active_set_count - 1, active_set_array, cell_index);
							
							/* Set the flag to indicate that the Active Set	*/
							/* needs to be re-sorted.						*/
							sort_needed = OPC_TRUE;
							}
						else
							sort_needed = OPC_FALSE;
						
						/* Decrement the cell count of the Active Set.		*/
						active_set_count--;
						
						/* Move the last cell of the Active Set to the		*/
						/* Monitored Set and sort the Monitored Set.		*/
						op_prg_mem_copy (&(active_set_array [active_set_count]), &(monitored_set_array [active_set_count - 1]), sizeof (UmtsT_L1mgr_Cell_Context));
						umts_layer1_mgr_monitored_set_sort ();
						
						/* Also sort the Active Set if necessary.			*/
						if (sort_needed == OPC_TRUE)
							umts_layer1_mgr_active_set_sort ();
						
						break;
						}
						
				    case UmtsC_1C_Code:
						{
						/* This indicates swapping of two cells between the	*/
						/* Active and Monitored Sets.						*/
				
						/* Extract the indices of the cells to be replaced	*/
						/* from the interrupt code.							*/
						rem_cell_index = (op_intrpt_code () & UMTSC_REMOTE_CODE_1C_OLD_CELL_MASK) >> (UMTSC_REMOTE_CODE_INFO_SIZE / 2);
						new_cell_index = op_intrpt_code () & UMTSC_REMOTE_CODE_1C_NEW_CELL_MASK;
						
						/* Print a debug statement if enabled.				*/
						if (ltrace_active)
							{
							sprintf (odb_message1, "the cell %d from the Active Set and with the cell %d from the Monitored Set",
								global_list_ues_per_node_b [rem_cell_index].cell_ID, global_list_ues_per_node_b [new_cell_index].cell_ID);
							op_prg_odb_print_minor ("Upon receiving a notification from GMM module replacing",
								odb_message1, "as a result of the current soft handover process of the surrounding UE.", OPC_NIL);
							}
				
						/* Find the location of the cells to be replaced in	*/
						/* their sets.										*/
						for (cell_index = active_set_count - 1; 
							 cell_index < monitored_set_size && monitored_set_array [cell_index].cell_index != new_cell_index; cell_index++);
						for (rep_cell_index = active_set_count - 1; 
							 rep_cell_index >= 0 && active_set_array [rep_cell_index].cell_index != rem_cell_index; rep_cell_index--);
						
						/* Check for any errors.							*/
						if (cell_index == monitored_set_size || rep_cell_index < 0)
							op_sim_end ("Error: Could not find at least one of the cell for replacement in the sets.", "", "", "");
						
						/* Swap the two cells of the two sets.				*/
						umts_layer1_mgr_set_entry_swap (active_set_array, rep_cell_index, monitored_set_array, cell_index);
						
						/* Sort the two sets.								*/
						umts_layer1_mgr_active_set_sort ();
						umts_layer1_mgr_monitored_set_sort ();
						
						break;
						}
				
					case UmtsC_1C_HH_Code:
						{
						/* This indicates a replacement between the Active	*/
						/* and Monitored Sets as a result of a hard 		*/
						/* handover. 										*/
						
						/* Extract the cell index of the new Node-B from	*/
						/* the interrupt code.								*/
						new_cell_index = op_intrpt_code () & UMTSC_REMOTE_CODE_INFO_MASK;
						
						/* Print a debug statement if enabled.				*/
						if (ltrace_active)
							{
							sprintf (odb_message1, "replacing the cell %d in the Active Set with the cell %d in the Monitored Set",
								global_list_ues_per_node_b [active_set_array [0].cell_index].cell_ID,
								global_list_ues_per_node_b [new_cell_index].cell_ID);
							op_prg_odb_print_minor ("Upon receiving a notification from GMM module",
								odb_message1, "as a result of the current hard handover process of the surrounding UE.", OPC_NIL);
							}
				
						/* Find the location of the new active cell in the	*/
						/* current monitored set. It is very likely to be	*/
						/* the first one but not guaranteed.				*/
						for (cell_index = 0; cell_index < monitored_set_size && monitored_set_array [cell_index].cell_index != new_cell_index; cell_index++);
						
						/* Check for any errors.							*/
						if (cell_index == monitored_set_size)
							op_sim_end ("Error: New cell of the hard handover is not in the Monitored Set.", "", "", "");
						
						/* Update the GMM statistic that records the IDs of	*/
						/* the cell removed from the Active Set.			*/
						op_stat_write (*active_set_remove_shptr, (double) global_list_ues_per_node_b [active_set_array [0].cell_index].cell_ID);
						
						/* Perform the swap.								*/
						umts_layer1_mgr_set_entry_swap (active_set_array, 0, monitored_set_array, cell_index);
						
						/* Re-sort the resulting Monitored Set.				*/
						umts_layer1_mgr_monitored_set_sort ();
						
						break;
						}
					default:
						umts_layer1_mgr_sim_end ("Unexpected Remote Interrupt Code (internal error).", OPC_NIL, OPC_NIL);
					}
						
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (SET_CONFIG) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "SET_CONFIG", "umts_layer1_mgr [SET_CONFIG exit execs]")


			/** state (SET_CONFIG) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "SET_CONFIG", "ACTIVE", "tr_21", "umts_layer1_mgr [SET_CONFIG -> ACTIVE : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"umts_layer1_mgr")
		}
	}




void
_op_umts_layer1_mgr_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_umts_layer1_mgr_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Print out the "Active Set" and "Monitored Set" for		*/
		/* debugging purposes.										*/
		umts_layer1_mgr_sets_print ();
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_umts_layer1_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_umts_layer1_mgr_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_umts_layer1_mgr_svar function. */
#undef self_id
#undef node_id
#undef own_process_record_hdl
#undef x_pos
#undef y_pos
#undef z_pos
#undef update_threshold
#undef cur_x_pos
#undef cur_y_pos
#undef cur_z_pos
#undef location_update_time
#undef own_ue_index
#undef own_imsi
#undef active_set_array
#undef monitored_set_array
#undef soft_supported
#undef active_set_size
#undef active_set_count
#undef monitored_set_size
#undef rx_bkgnoise
#undef debug_mode
#undef node_b_eval_time
#undef active_set_add_shptr
#undef active_set_remove_shptr
#undef md_threshold
#undef md_hysteresis
#undef rep_hysteresis
#undef stat_pilot_channel_power
#undef monitored_plus_active_set_size
#undef cn_id
#undef cn_index
#undef ue_name
#undef stat_pilot_channel_active_set_power
#undef stat_highest_power_active_set_cell_id
#undef cell_state

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_umts_layer1_mgr_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_umts_layer1_mgr_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (umts_layer1_mgr)",
		sizeof (umts_layer1_mgr_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_umts_layer1_mgr_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	umts_layer1_mgr_state * ptr;
	FIN_MT (_op_umts_layer1_mgr_alloc (obtype))

	ptr = (umts_layer1_mgr_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "umts_layer1_mgr [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_umts_layer1_mgr_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	umts_layer1_mgr_state		*prs_ptr;

	FIN_MT (_op_umts_layer1_mgr_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (umts_layer1_mgr_state *)gen_ptr;

	if (strcmp ("self_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->self_id);
		FOUT
		}
	if (strcmp ("node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_id);
		FOUT
		}
	if (strcmp ("own_process_record_hdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_hdl);
		FOUT
		}
	if (strcmp ("x_pos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->x_pos);
		FOUT
		}
	if (strcmp ("y_pos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->y_pos);
		FOUT
		}
	if (strcmp ("z_pos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->z_pos);
		FOUT
		}
	if (strcmp ("update_threshold" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->update_threshold);
		FOUT
		}
	if (strcmp ("cur_x_pos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cur_x_pos);
		FOUT
		}
	if (strcmp ("cur_y_pos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cur_y_pos);
		FOUT
		}
	if (strcmp ("cur_z_pos" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cur_z_pos);
		FOUT
		}
	if (strcmp ("location_update_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->location_update_time);
		FOUT
		}
	if (strcmp ("own_ue_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_ue_index);
		FOUT
		}
	if (strcmp ("own_imsi" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_imsi);
		FOUT
		}
	if (strcmp ("active_set_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_set_array);
		FOUT
		}
	if (strcmp ("monitored_set_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->monitored_set_array);
		FOUT
		}
	if (strcmp ("soft_supported" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->soft_supported);
		FOUT
		}
	if (strcmp ("active_set_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_set_size);
		FOUT
		}
	if (strcmp ("active_set_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_set_count);
		FOUT
		}
	if (strcmp ("monitored_set_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->monitored_set_size);
		FOUT
		}
	if (strcmp ("rx_bkgnoise" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rx_bkgnoise);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("node_b_eval_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_b_eval_time);
		FOUT
		}
	if (strcmp ("active_set_add_shptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_set_add_shptr);
		FOUT
		}
	if (strcmp ("active_set_remove_shptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_set_remove_shptr);
		FOUT
		}
	if (strcmp ("md_threshold" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->md_threshold);
		FOUT
		}
	if (strcmp ("md_hysteresis" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->md_hysteresis);
		FOUT
		}
	if (strcmp ("rep_hysteresis" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rep_hysteresis);
		FOUT
		}
	if (strcmp ("stat_pilot_channel_power" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_pilot_channel_power);
		FOUT
		}
	if (strcmp ("monitored_plus_active_set_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->monitored_plus_active_set_size);
		FOUT
		}
	if (strcmp ("cn_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cn_id);
		FOUT
		}
	if (strcmp ("cn_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cn_index);
		FOUT
		}
	if (strcmp ("ue_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->ue_name);
		FOUT
		}
	if (strcmp ("stat_pilot_channel_active_set_power" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_pilot_channel_active_set_power);
		FOUT
		}
	if (strcmp ("stat_highest_power_active_set_cell_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_highest_power_active_set_cell_id);
		FOUT
		}
	if (strcmp ("cell_state" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cell_state);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

