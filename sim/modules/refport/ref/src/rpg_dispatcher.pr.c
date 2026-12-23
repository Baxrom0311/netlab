/* PROVENANCE: the reference's own process model traf_gen/rpg_dispatcher.pr.m, OPNET Modeler 14.5
 * standard model library, turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m rpg_dispatcher -mod_dirs C:\Users\Docker\nlgen_pr
 * (30941 bytes, 804 lines as generated; sha256 45aa706facac0c114f8e4c02a49ca776f45238bfeb8ec6479834e45f4fc558db).
 * The installation ships this model as a .pr.m only. Manifest row: model `rpg_dispatcher` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: rpg_dispatcher.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char rpg_dispatcher_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA4A 6B2AFA4A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/** Include files.					**/
#include <rpg.h>
#include <ip_higher_layer_proto_reg_sup.h>

/** Global variables.				**/

/* Flag to prevent redundant multiple readings of the	*/
/* simulation attributes.								*/
Boolean		rpg_sim_attrs_read = OPC_FALSE;

/* Globally set starting time of RPG processes.			*/
double		rpg_start_time     = 100.0;

/** Interrupt codes.				**/
#define		RPGC_INIT		-1
#define		RPGC_START		0

/** Constant definitions.			**/

/* Fragmentation threshold of packets in bits while		*/
/* running over a MAC module.							*/
#define		RPGC_MAX_MAC_PK_SIZE		12000

/** Function prototypes.			**/
static void		rpg_dispatcher_register_self (void);
static void		rpg_dispatcher_sv_init (void);
static void		rpg_sent_stats_update (RpgT_Sent_Stathandles *sent_stats_hndl_ptr, double size);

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
	Objid	                  		my_node_objid                                   ;	/* Object identifier of the surrounding node.  */
	Objid	                  		my_subnet_objid                                 ;	/* Object identifier of the surrounding subnet.  */
	RpgT_Dispatch_Info*	    		dispatch_info_ptr                               ;	/* Data structure that contains the information   */
	                        		                                                	/* that is passed to the rpg_mgr child processes  */
	                        		                                                	/* during invocation.                             */
	int	                    		instrm_from_low                                 ;	/* Index of the lower layer stream.  */
	OmsT_Aa_Address_Handle	 		aa_addr_handle                                  ;	/* Handle to the pool of all MAC addresses in the  */
	                        		                                                	/* network.                                         */
	Stathandle	             		local_packets_received_hndl                     ;	/* Statictic handle for local packet throughput.  */
	Stathandle	             		local_bits_received_hndl                        ;	/* Statictic handle for local bit throughput.  */
	Stathandle	             		local_delay_hndl                                ;	/* Statictic handle for local end-to-end delay.  */
	Stathandle	             		global_packets_received_hndl                    ;	/* Statictic handle for global packet throughput.  */
	Stathandle	             		global_bits_received_hndl                       ;	/* Statictic handle for global bit throughput.  */
	RpgT_Operation_Mode	    		mode                                            ;	/* Flag indicating being running over a MAC module  */
	                        		                                                	/* or IP module.                                    */
	} rpg_dispatcher_state;

#define my_objid                		op_sv_ptr->my_objid
#define my_node_objid           		op_sv_ptr->my_node_objid
#define my_subnet_objid         		op_sv_ptr->my_subnet_objid
#define dispatch_info_ptr       		op_sv_ptr->dispatch_info_ptr
#define instrm_from_low         		op_sv_ptr->instrm_from_low
#define aa_addr_handle          		op_sv_ptr->aa_addr_handle
#define local_packets_received_hndl		op_sv_ptr->local_packets_received_hndl
#define local_bits_received_hndl		op_sv_ptr->local_bits_received_hndl
#define local_delay_hndl        		op_sv_ptr->local_delay_hndl
#define global_packets_received_hndl		op_sv_ptr->global_packets_received_hndl
#define global_bits_received_hndl		op_sv_ptr->global_bits_received_hndl
#define mode                    		op_sv_ptr->mode

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	rpg_dispatcher_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((rpg_dispatcher_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
rpg_dispatcher_register_self (void)
	{
	char				proc_model_name [128];
	OmsT_Pr_Handle		own_process_record_handle;
	Prohandle			own_prohandle;

	/** Register this process in the model-wide process registry	**/
	/** to be discovered by the lower layer.						**/
	FIN (rpg_dispatcher_register_self ());

	/* Obtain the process model name and process handle.			*/
	op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
	own_prohandle = op_pro_self ();

	/* Register this process in the model-wide process registry		*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (my_node_objid, my_objid, own_prohandle, proc_model_name);

	/* Set the protocol attribute to "rpg" for ip_encap to discover	*/
	/* and location to "mac_if" for MAC module to discover, to		*/
	/* cover both possible RPG node configurations.					*/
	oms_pr_attr_set (own_process_record_handle,
					 "protocol", OMSC_PR_STRING, "rpg",
					 "location", OMSC_PR_STRING, "mac_if",
			 		 OPC_NIL);
	FOUT;
	}

static void
rpg_dispatcher_sv_init (void)
	{

	/** Initializes all state variables used in this process model.	**/
	FIN (rpg_dispatcher_sv_init ());

	/* Obtain the object identifiers for the surrounding module,	*/
	/* node and subnet.												*/
	my_objid         = op_id_self ();
	my_node_objid    = op_topo_parent (my_objid);
	my_subnet_objid  = op_topo_parent (my_node_objid);

	/* Allocate memory for the information to be passed to the		*/
	/* spawned "rpg_mgr" child processes.							*/
	dispatch_info_ptr = (RpgT_Dispatch_Info *) op_prg_mem_alloc (sizeof (RpgT_Dispatch_Info));

	/* Register the local and global statictics.					*/
	local_packets_received_hndl  = op_stat_reg ("RPG.Traffic Received (packets/sec)",	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_bits_received_hndl	 = op_stat_reg ("RPG.Traffic Received (bits/sec)",		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_delay_hndl             = op_stat_reg ("RPG.Delay (secs)",						OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL); 
	global_packets_received_hndl = op_stat_reg ("RPG.Traffic Received (packets/sec)",	OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL); 
	global_bits_received_hndl	 = op_stat_reg ("RPG.Traffic Received (bits/sec)",		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL); 
	FOUT;
	}

extern int
rpg_pk_send (OmsT_Dist_Handle pk_size_dist_ptr, RpgT_Operation_Mode op_mode, unsigned int dest_addr, Ici* pk_fwd_iciptr,
			 int outstrm, RpgT_Sent_Stathandles *sent_stats_hndl_ptr, int tos)
	{
	Packet*				pkptr;
	double		pk_size, bits_left;

	/** All RPG sources (child processes) call this function to		**/
	/** to generate packets and send them to the out-stream for the	**/
	/** lower layer. The function creates the packet, updates the	**/
	/** ICI fields, installs the ICI, divides the packet into		**/
	/** segments if it is necessary, updates the related local and	**/
	/** global statistics and then finally sends the packet. It		**/
	/** returns the size of the generated packet.					**/ 
	FIN (rpg_pk_send (pk_size_dist_ptr, op_mode, dest_addr, pk_fwd_iciptr, outstrm, sent_stats_hndl_ptr));

	/* Create a bulk packet using packet size PDF. Make sure no		*/
	/* packets with negative size is created.						*/
	do
		{
		pk_size = (double) ceil (oms_dist_outcome (pk_size_dist_ptr));
		pk_size = pk_size - fmod (pk_size, 8.0);
		} while (pk_size < 1);

	pkptr = op_pk_create (pk_size);

	/* We need to associate an ICI with our stream interrupt. The	*/
	/* type of the ICI depends on whether we are operating over a	*/
	/* MAC module or IP module.										*/
	if (op_mode == RpgC_Over_MAC)
		{
		/* We are operating over a MAC module. Hence use the MAC	*/
		/* request ICI to associate with the packet forward. Fill	*/
		/* the destination address field.							*/
		op_ici_attr_set (pk_fwd_iciptr, "dest_addr", (int) dest_addr);		
		}
	else
		{
		/* We are operating over IP module via IP-ENCAP module.		*/
		/* Then the ICI associated with the packet forward has the	*/
		/* type of "ip_encap_req_v4". Fill the necessary fields.	*/
		op_ici_attr_set (pk_fwd_iciptr, "dest_addr", (int) dest_addr);
		op_ici_attr_set (pk_fwd_iciptr, "Type of Service", tos);
		}

	/* Install the interface communication information.				*/
	op_ici_install (pk_fwd_iciptr);

	/* Send the packet to the lower layer. If we are running over	*/
	/* MAC layer and if the packet is too big to be accepted by		*/
	/* this layer, then segment the packet into smaller packets.	*/
	if ((op_mode == RpgC_Over_MAC) && (pk_size > RPGC_MAX_MAC_PK_SIZE))
		{
		/* First send the already created packet after adjusting	*/
		/* its size.												*/
		op_pk_total_size_set (pkptr, RPGC_MAX_MAC_PK_SIZE);
		rpg_sent_stats_update (sent_stats_hndl_ptr, (double) RPGC_MAX_MAC_PK_SIZE);
		op_pk_send (pkptr, outstrm);
	
		/* Create and send other segments of maximum size if		*/
		/* necessary.												*/
		for (bits_left = pk_size - RPGC_MAX_MAC_PK_SIZE; bits_left > RPGC_MAX_MAC_PK_SIZE;)
			{
			/* Create a maximum size packet and send it.			*/
			pkptr = op_pk_create (RPGC_MAX_MAC_PK_SIZE);			
			rpg_sent_stats_update (sent_stats_hndl_ptr, (double) RPGC_MAX_MAC_PK_SIZE);
			op_pk_send (pkptr, outstrm);

			/* Update the count of bits left.						*/
			bits_left -= RPGC_MAX_MAC_PK_SIZE;
			}

		/* Finally send the remaining bits in the final segment.	*/
		pkptr = op_pk_create (bits_left);			
		rpg_sent_stats_update (sent_stats_hndl_ptr, (double) bits_left);
		op_pk_send (pkptr, outstrm);
		}
	else
		{
		/* No segmentation is necessary. Just send the packet.		*/
		rpg_sent_stats_update (sent_stats_hndl_ptr, (double) pk_size);
		op_pk_send (pkptr, outstrm);
		}

	/* Return the size of the generated packet.						*/
	FRET (pk_size);
	}

static void
rpg_sent_stats_update (RpgT_Sent_Stathandles *sent_stats_hndl_ptr, double size)
	{

	/** This function updates the local and global statictics		**/
	/** related with packet sending.								**/
	FIN (rpg_sent_stats_update (sent_stats_hndl_ptr, size));

	/* Update the local and global sent statistics.					*/
	op_stat_write (sent_stats_hndl_ptr->local_bits_sent_hndl,     size);
	op_stat_write (sent_stats_hndl_ptr->local_bits_sent_hndl,     0.0);
	op_stat_write (sent_stats_hndl_ptr->local_packets_sent_hndl,  1.0);
	op_stat_write (sent_stats_hndl_ptr->local_packets_sent_hndl,  0.0);
	op_stat_write (sent_stats_hndl_ptr->global_bits_sent_hndl,    size);
	op_stat_write (sent_stats_hndl_ptr->global_bits_sent_hndl,    0.0);
	op_stat_write (sent_stats_hndl_ptr->global_packets_sent_hndl, 1.0);
	op_stat_write (sent_stats_hndl_ptr->global_packets_sent_hndl, 0.0);
	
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
	void rpg_dispatcher (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_rpg_dispatcher_init (int * init_block_ptr);
	void _op_rpg_dispatcher_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_rpg_dispatcher_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_rpg_dispatcher_alloc (VosT_Obtype, int);
	void _op_rpg_dispatcher_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
rpg_dispatcher (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (rpg_dispatcher ());

		{
		/* Temporary Variables */
		/* Used in the "discover" state.	*/
		List*					proc_record_handle_lptr;
		int						proc_record_handle_list_size;
		OmsT_Pr_Handle  		low_prh;
		double					net_address;
		int						low_address;
		int						outstrm_to_low;
		Objid					low_module_objid;
		
		/* Used in the "dispatch" state.	*/
		Objid					trafgen_params_comp_objid;
		int						row_count;
		int						i;
		Prohandle				rpg_mgr_prh;
		
		/* Used in the "sink" state.		*/
		Packet*					pkptr;
		double					pk_size;
		
		/* Used to register RPG				*/
		int						higher_layer_proto_id;
		
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("rpg_dispatcher")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "rpg_dispatcher [init enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [init enter execs]", state0_enter_exec)
				{
				/* Initialize the state variables used by this model.					*/
				rpg_dispatcher_sv_init ();
				
				/* Register RPG as a higher layer protocol over IP layer and retrieve	*/
				/* an auto-assigned protocol id.										*/
				higher_layer_proto_id = IpC_Protocol_Unspec;
				Ip_Higher_Layer_Protocol_Register ("rpg", &higher_layer_proto_id);
				
				/* Register this process in the network wide process registery so that	*/
				/* lower layer can detect our existence.								*/
				rpg_dispatcher_register_self ();
				
				/* Read RPG related simulation attribute values into global variables	*/
				/* unless another rpg_dispatcher process already did this task.			*/
				if (rpg_sim_attrs_read == OPC_FALSE)
					{
					/*  We are the first. Read the attributes if they exist (otherwise	*/
					/* the default value is 100.0 secs).								*/
					if (op_ima_sim_attr_exists ("RPG Start Time") == OPC_TRUE)
						op_ima_sim_attr_get (OPC_IMA_DOUBLE, "RPG Start Time", &rpg_start_time);
				
					/* Switch the flag.													*/
					rpg_sim_attrs_read = OPC_TRUE;
					}
				
				/* Schedule a self interrupt to wait for lower layer process to			*/
				/* initialize and register itself in the model-wide process registry.	*/
				/* This is necessary since global RPG start time may have been set as	*/
				/* low as zero seconds, which is acceptable when operating over MAC		*/
				/* layer.																*/
				op_intrpt_schedule_self (op_sim_time (), RPGC_INIT);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"rpg_dispatcher")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "rpg_dispatcher [init exit execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [init exit execs]", state0_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "init", "wait", "tr_31", "rpg_dispatcher [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (dispatch) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "dispatch", state1_enter_exec, "rpg_dispatcher [dispatch enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [dispatch enter execs]", state1_enter_exec)
				{
				/** Determine the number of rows under Traffic Generation Parameters	*/
				/** compound attribute and spawn an rpg_mgrp process for each row, i.e.	*/
				/** for each arrival process specification.								*/
				
				/* Get a handle to the Traffic Generation Parameters compound attribute.*/
				op_ima_obj_attr_get (my_objid, "Traffic Generation Parameters", &trafgen_params_comp_objid);
				
				/* Obtain the row count and spawn an rpg_mgr for each row.				*/
				row_count = op_topo_child_count (trafgen_params_comp_objid, OPC_OBJTYPE_GENERIC);
				for (i = 0; i < row_count; i++)
					{
					/* Get the object ID of the associated row for the next child.		*/
					dispatch_info_ptr->trafgen_params_objid = op_topo_child (trafgen_params_comp_objid, OPC_OBJTYPE_GENERIC, i);
				
					/* Spawn and invoke the child process.								*/
					rpg_mgr_prh = op_pro_create ("rpg_mgr", OPC_NIL);
					op_pro_invoke (rpg_mgr_prh, dispatch_info_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (dispatch) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "dispatch", "rpg_dispatcher [dispatch exit execs]")


			/** state (dispatch) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "dispatch", "sink", "tr_1", "rpg_dispatcher [dispatch -> sink : default / ]")
				/*---------------------------------------------------------*/



			/** state (sink) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "sink", state2_enter_exec, "rpg_dispatcher [sink enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [sink enter execs]", state2_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"rpg_dispatcher")


			/** state (sink) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "sink", "rpg_dispatcher [sink exit execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [sink exit execs]", state2_exit_exec)
				{
				/* Remove the packet from stream.										*/
				pkptr = op_pk_get (instrm_from_low);
				
				/* Update the "Traffic Received" statistics.							*/
				pk_size = (double) op_pk_total_size_get (pkptr);
				op_stat_write (local_bits_received_hndl,     pk_size);
				op_stat_write (local_bits_received_hndl,     0.0);
				op_stat_write (local_packets_received_hndl,  1.0);
				op_stat_write (local_packets_received_hndl,  0.0);
				op_stat_write (global_bits_received_hndl,    pk_size);
				op_stat_write (global_bits_received_hndl,    0.0);
				op_stat_write (global_packets_received_hndl, 1.0);
				op_stat_write (global_packets_received_hndl, 0.0);
				
				/* Update the "Delay" statistic.										*/
				op_stat_write (local_delay_hndl, op_sim_time () - op_pk_creation_time_get (pkptr));
				
				/* Destroy the received packet, and the associated ICI if we are		*/
				/* operating over IP layer.												*/
				if (mode == RpgC_Over_IP)
					op_ici_destroy (op_intrpt_ici ());
				op_pk_destroy (pkptr);
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (sink) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "sink", "sink", "tr_17", "rpg_dispatcher [sink -> sink : default / ]")
				/*---------------------------------------------------------*/



			/** state (discover) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "discover", state3_enter_exec, "rpg_dispatcher [discover enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [discover enter execs]", state3_enter_exec)
				{
				/* Schedule a self interrupt, that will indicate the completion of		*/
				/* lower layer initializations. We will perform the discovery process	*/
				/* following the delivery of this interrupt, i.e. in the exit execs of	*/
				/* this state.															*/
				op_intrpt_schedule_self (op_sim_time (), RPGC_START);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"rpg_dispatcher")


			/** state (discover) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "discover", "rpg_dispatcher [discover exit execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [discover exit execs]", state3_exit_exec)
				{
				/** In this state we try to discover whether we are running over a MAC	**/
				/** module or IP module. We assume that if our node has registered		**/
				/** exactly one IP module then we are running over IP. If there is not	**/
				/** any registered IP module, and if there is exactly one MAC module	**/
				/** registered under this node, then we assume running over that MAC	**/
				/** module. All other cases are considered as incorrect configuration	**/
				/** and cause simulation termination.									**/
				
				/* First check whether we have an IP module in the same node.			*/
				proc_record_handle_lptr = op_prg_list_create ();
				oms_pr_process_discover (my_objid, proc_record_handle_lptr,
										 "node objid",	OMSC_PR_OBJID,		my_node_objid,
										 "protocol", 	OMSC_PR_STRING,		"ip_encap",
										 OPC_NIL);
				
				/* Check the number of modules matching to the given discovery query.	*/
				proc_record_handle_list_size = op_prg_list_size (proc_record_handle_lptr);
				if (proc_record_handle_list_size > 1)
					{
					/* A node with multiple IP modules is not an acceptable				*/
					/* configuration. Terminate the simulation.							*/
					op_sim_end ("Error: Multiple IP modules are found in the surrounding node.", "", "", "");
					}
				else if (proc_record_handle_list_size == 1)
					{
					/* We have exactly one ip_encap module in the surrounding node and	*/
					/* we should be running over this module. Get a handle to its		*/
					/* process record.													*/
					low_prh = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_lptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the module objid of the IP-ENCAP module and using that	*/
					/* determine our stream numbers with the lower layer.				*/
					oms_pr_attr_get (low_prh, "module objid", OMSC_PR_OBJID, &low_module_objid);
					oms_tan_neighbor_streams_find (my_objid, low_module_objid, &instrm_from_low, &outstrm_to_low);
				
					/* Update the parent-child memory with the information we just		*/
					/* obtained about our lower layer neighbor.							*/
					dispatch_info_ptr->operation_mode  = RpgC_Over_IP;
					dispatch_info_ptr->outstrm_to_low  = outstrm_to_low;
					dispatch_info_ptr->subnet_objid    = my_subnet_objid;
					dispatch_info_ptr->start_time      = rpg_start_time;
				
					/* Also initialize two remaining fields, although they will not be	*/
					/* used.															*/
					dispatch_info_ptr->src_address     = 0;
					dispatch_info_ptr->aa_addr_hndl    = OPC_NIL;
					}
				else
					{
					/* The surrounding node does not contain any IP module. Check for	*/
					/* the existence of a MAC module.									*/
					oms_pr_process_discover (my_objid, proc_record_handle_lptr,
											 "node objid",	OMSC_PR_OBJID,		my_node_objid,
											 "protocol", 	OMSC_PR_STRING,		"mac",
											 OPC_NIL);
					
					/* Acceptable configuration allows exactly one MAC module.			*/
					if (op_prg_list_size (proc_record_handle_lptr) != 1)
						op_sim_end ("Error: Zero or multiple MAC modules are found in the surrounding node,",
									"which also does not contain an IP module.", "", "");
				
					/*	Obtain a handle on the MAC process record.						*/
					low_prh = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_lptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the module objid of the MAC module. 						*/
					oms_pr_attr_get (low_prh, "module objid", OMSC_PR_OBJID, &low_module_objid);
				
					/* Obtain the stream numbers connected to and from the MAC module.	*/
					oms_tan_neighbor_streams_find (my_objid, low_module_objid, &instrm_from_low, &outstrm_to_low);
				
					/* Obtain the MAC address and auto address handle of the neighbor	*/
					/* MAC module.														*/
					oms_pr_attr_get (low_prh, "address",             OMSC_PR_NUMBER,  &net_address);
					oms_pr_attr_get (low_prh, "auto address handle", OMSC_PR_POINTER, &aa_addr_handle);
					low_address = (int) net_address;
				
					/* Update the parent-child memory with the information we just		*/
					/* obtained about our lower layer neighbor.							*/
					dispatch_info_ptr->operation_mode  = RpgC_Over_MAC;
					dispatch_info_ptr->outstrm_to_low  = outstrm_to_low;
					dispatch_info_ptr->src_address     = (unsigned int) low_address;
					dispatch_info_ptr->aa_addr_hndl    = aa_addr_handle;
					dispatch_info_ptr->subnet_objid    = my_subnet_objid;
					dispatch_info_ptr->start_time      = rpg_start_time;
					}
				
				/* Store the operation mode information into a state variable for		*/
				/* quicker access in the "sink" state while destroying the received		*/
				/* packets.																*/
				mode = dispatch_info_ptr->operation_mode;
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (discover) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "discover", "dispatch", "tr_29", "rpg_dispatcher [discover -> dispatch : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "wait", state4_enter_exec, "rpg_dispatcher [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_dispatcher [wait enter execs]", state4_enter_exec)
				{
				/* Wait for one more wave of interrupts to gurantee that lower layers	*/
				/* will have finalized their address resolution when we query for the	*/
				/* address (and other) information in the exit execs of discover state.	*/
				op_intrpt_schedule_self (op_sim_time (), RPGC_INIT);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"rpg_dispatcher")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "wait", "rpg_dispatcher [wait exit execs]")


			/** state (wait) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "wait", "discover", "tr_32", "rpg_dispatcher [wait -> discover : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"rpg_dispatcher")
		}
	}




void
_op_rpg_dispatcher_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_rpg_dispatcher_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_rpg_dispatcher_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_rpg_dispatcher_svar function. */
#undef my_objid
#undef my_node_objid
#undef my_subnet_objid
#undef dispatch_info_ptr
#undef instrm_from_low
#undef aa_addr_handle
#undef local_packets_received_hndl
#undef local_bits_received_hndl
#undef local_delay_hndl
#undef global_packets_received_hndl
#undef global_bits_received_hndl
#undef mode

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_rpg_dispatcher_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_rpg_dispatcher_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (rpg_dispatcher)",
		sizeof (rpg_dispatcher_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_rpg_dispatcher_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	rpg_dispatcher_state * ptr;
	FIN_MT (_op_rpg_dispatcher_alloc (obtype))

	ptr = (rpg_dispatcher_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "rpg_dispatcher [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_rpg_dispatcher_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	rpg_dispatcher_state		*prs_ptr;

	FIN_MT (_op_rpg_dispatcher_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (rpg_dispatcher_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("my_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_objid);
		FOUT
		}
	if (strcmp ("my_subnet_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_subnet_objid);
		FOUT
		}
	if (strcmp ("dispatch_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dispatch_info_ptr);
		FOUT
		}
	if (strcmp ("instrm_from_low" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->instrm_from_low);
		FOUT
		}
	if (strcmp ("aa_addr_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aa_addr_handle);
		FOUT
		}
	if (strcmp ("local_packets_received_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_packets_received_hndl);
		FOUT
		}
	if (strcmp ("local_bits_received_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_bits_received_hndl);
		FOUT
		}
	if (strcmp ("local_delay_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_delay_hndl);
		FOUT
		}
	if (strcmp ("global_packets_received_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_packets_received_hndl);
		FOUT
		}
	if (strcmp ("global_bits_received_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_bits_received_hndl);
		FOUT
		}
	if (strcmp ("mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mode);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

