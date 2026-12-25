/* PROVENANCE: the reference's own process model llm/llm_mac.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m llm_mac -mod_dirs C:\Users\Docker\nlgen_pr
 * (217560 bytes, 6145 lines as generated; sha256 e45980bc01a105fd20d3fe63a56f9f5fe499a5f525c1c68d3ffd165acf85da99).
 * The installation ships this model as a .pr.m only. Manifest row: model `llm_mac` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: llm_mac.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char llm_mac_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA3E 6B2AFA3E 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/*	Header files required for proper functioning.	*/
#include	<oms_pr.h>
#include	<oms_tan.h>
#include	<oms_bkg_util.h>
#include	<llm_mac.h>
#include 	<oms_data_def.h>
#include	<ethernet_support.h>
#include	<ip_addr_v4.h>
#include	<ip_dgram_sup.h>
#include	<tcp_seg_sup.h>
#include	<udp_dgram_sup.h>
#include	<math.h>
#include	<string.h>
#include    <oms_bgutil.h>
#include	<oms_dist_support.h>
#include	<oms_auto_addr_support.h>
#include 	<ip_rte_v4.h>
#include	<ip_support.h>

/**	Transition macros.	**/
#define		LlmC_Shared_Lan_Pkt_Svc_Complete	999
#define		LlmC_Shared_Lan_Media_Idle			9999

/*	A self-interrupt indicates service completion.	*/
#define SVC_COMPLETION  (intrpt_type == OPC_INTRPT_SELF)

/*	A stream interrupt indicates packet arrival.	*/
/*	(packets arrive from both within and outside	*/
/*	the LAN node.)									*/
#define ARRIVAL			(intrpt_type == OPC_INTRPT_STRM)

/*	Server is idle -- packet servicing for the next	*/
/*	packet in line may  begin.						*/
#define	SVC_START		(svc_start == OPC_TRUE)

/*	When a packet service completes, it is required	*/
/*	to check whether there are more packets that	*/
/*	can be processed for that server.  This			*/
/*	transition indicates that the queue is empty.	*/
#define	QUEUE_EMPTY		(queue_empty == OPC_TRUE)

/*	Each LAN node can have one server.	*/
#define	EthC_Lan_Num_Servers				1

/*	Constants to be used while acting in shared mode.	*/
#define	LlmC_Load_Based_Packet_Loss			-1.0
#define LlmC_Cont_Delay_Load_Based			-1
#define LlmC_Cont_Delay_Attr_Based			-2
#define LlmC_Pkt_Loss_Ratio_Load_Based		-3

/*	For token ring and FDDI LANs, it is required to	*/
/*	have unique ring identifiers. Use a global		*/
/*	variable to make these assignments.				*/
int						llm_mac_ring_id = 10000;

/*	Window size for collecting instantaneous load	*/
/*	statistics (in bits/sec) used in shared LLM.	*/
static double			bin_size = 1.0;

/*	In shared LANs, every packet gets queued in a	*/
/*	common buffer. The buffer contains entries of	*/
/*	the following type.								*/
typedef struct
	{
	Packet*			pkptr;		/* Packet to be queued.			*/
	int				instrm;		/* Stream on which it arrived.	*/
	} LlmT_Shared_Queue_Element;

/* Static flags for checking if there is any routed		*/
/* background utilization in this simulation.			*/
static Boolean do_routed_bgutil = OPC_FALSE;

/* Function declarations. */
static void		llm_mac_pk_stats_update_endsim (void * dummy_state, int dummy_code);
static void     llm_mac_pk_stats_update (Packet* pkptr, double * last_stat_update_time_ptr,
					OmsT_Bgutil_Routed_State** bgutil_routed_state_pptr, 
					Stathandle * packet_sec_shandle_ptr, Stathandle * bit_sec_shandle_ptr);
static void		llm_mac_static_bgutil_get (double update_time, double routed_bps,
					double routed_pps, double *static_bps, double *static_pps, void* dummy);
static void		llm_mac_bgutil_info_init ();
static Boolean	llm_mac_check_pkt_discard ();
static void		llm_mac_check_neighbor_configuration (Objid neighbor_node_objid);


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
	OpT_Int64	              		my_address                                      ;
	Objid	                  		own_id                                          ;
	Objid	                  		own_node_objid                                  ;
	Prohandle	              		own_prohandle                                   ;
	int	                    		intrpt_type                                     ;
	int	                    		intrpt_code                                     ;
	Ici*	                   		llc_iciptr                                      ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;
	LlmT_Lan_Type	          		lan_mac_type                                    ;
	int	                    		num_wkstn                                       ;
	LlmT_Lan_Handle	        		my_lanhandle                                    ;	/* Define variable to store lan hanlde. */
	int	                    		instrm_from_arp                                 ;	/* Define variables to store information on the    */
	                        		                                                	/* stream indexes on which to transmit and receive */
	                        		                                                	/* packets from arp module.                        */
	int	                    		outstrm_to_arp                                  ;
	int*	                   		instrm_to_ext_mem_map_ptr                       ;	/* Array for storing external member id for all streams. */
	int*	                   		outstrm_to_ext_mem_map_ptr                      ;
	int	                    		external_mem_count                              ;	/* Counters for recording total number of internal */
	                        		                                                	/* and external members.                           */
	int	                    		internal_mem_count                              ;
	int	                    		device_count                                    ;	/* Total number of device for the LAN node. */
	LlmT_Lan_Technology	    		lan_technology                                  ;	/* Operational mode (HDX or FDX) and hub connectivity */
	                        		                                                	/* information.                                       */
	double	                 		switching_speed                                 ;	/* Lan switching speed. */
	Objid	                  		bgutil_objid                                    ;
	double	                 		interframe_gap                                  ;	/* Interframe gap between two successive packet */
	                        		                                                	/* transmissions.                               */
	int*	                   		input_port_server_status                        ;	/* Array for keeping record of server status for each */
	                        		                                                	/* queue. This is used in case of switched LAN.       */
	int*	                   		sw_proc_server_status                           ;
	int*	                   		output_port_server_status                       ;
	EthT_Sw_Lan_Dev_Record**			input_port_lptr                                 ;	/* Input Port Processing Table: */
	EthT_Sw_Lan_Dev_Record**			sw_proc_lptr                                    ;	/* Switch Processing Table: for switched LAN. */
	EthT_Sw_Lan_Dev_Record**			output_port_lptr                                ;	/* Output Port Processing Table: */
	EthT_Ip_Frag_List*	     		ip_frag_struct_ptr                              ;	/* IP Fragment List: contains ip fragments generated */
	                        		                                                	/* by internal members.                              */
	List*	                  		remote_device_table_lptr                        ;	/* Remote Device Table: contains information like mac */
	                        		                                                	/* address, instrm and outstrm for a remote device    */
	                        		                                                	/* connected to the LAN node via a connected device   */
	                        		                                                	/* (e.g.,switch or another LAN node.)                 */
	int	                    		remote_device_table_size                        ;
	LlmT_Bcast_Capable_Ext_Mem_Info*			bcast_capable_ext_mem_table_lptr                ;	/* Broadcast Capable External Member Table: contains */
	                        		                                                	/* information regarding instrm and outstrm for a    */
	                        		                                                	/* connected device (e.g., bridge,switch, hub or     */
	                        		                                                	/* a LLM (LAN level model) node.)                    */
	int	                    		bcast_capable_ext_mem_table_size                ;
	OpT_Int64	              		min_mac_addr                                    ;	/* Variables for storing minimum and maximum value of */
	                        		                                                	/* mac address.                                       */
	OpT_Int64	              		max_mac_addr                                    ;
	int	                    		llm_mac_trace_active                            ;	/* Variable used for enabling debugging. */
	Stathandle	             		ete_delay_stathandle                            ;	/* Statistic collection variables; */
	Stathandle	             		inbound_bps_stathandle                          ;
	Stathandle	             		inbound_pps_stathandle                          ;
	Stathandle	             		local_bps_stathandle                            ;
	Stathandle	             		local_pps_stathandle                            ;
	Stathandle	             		outbound_bps_stathandle                         ;
	Stathandle	             		outbound_pps_stathandle                         ;
	Stathandle	             		through_bps_stathandle                          ;
	Stathandle	             		through_pps_stathandle                          ;
	OmsT_Bkg_Util_Info*	    		my_bgutil_info_ptr                              ;	/* Backgroung utilization specification. */
	double	                 		packet_loss_ratio                               ;
	double	                 		media_cont_delay                                ;
	List*	                  		shared_llm_queue_lptr                           ;
	int	                    		shared_llm_queue_size                           ;
	double	                 		last_bin_end_time                               ;
	Stathandle	             		windowed_load_bps_stathandle                    ;
	double	                 		this_bin_bit_load                               ;
	double	                 		this_bin_pksize_total                           ;
	double	                 		this_bin_pkcount                                ;
	double	                 		last_bin_avg_pksize                             ;
	OmsT_Dist_Handle	       		contention_delay_dhandle                        ;
	int	                    		llm_mac_busy                                    ;
	OmsT_Bgutil_Routed_State*			shared_bgutil_routed_state_ptr                  ;	/* State for tracking routed background utililzation in the */
	                        		                                                	/* shared mode.  There is only one state ptr because all    */
	                        		                                                	/* traffic transitions through a single point.              */
	double	                 		pk_count_for_stat_update                        ;
	OpT_Packet_Size	        		pk_size_accum_for_stat_update                   ;
	OmsT_Bgutil_Routed_State*			local_bgutil_routed_state_ptr                   ;	/* State for tracking routed background utililzation for updating */
	                        		                                                	/* the statistics with background utilization traffic.            */
	double	                 		local_last_stat_update_time                     ;
	OmsT_Bgutil_Routed_State*			through_bgutil_routed_state_ptr                 ;
	double	                 		through_last_stat_update_time                   ;
	OmsT_Bgutil_Routed_State*			outbound_bgutil_routed_state_ptr                ;
	double	                 		outbound_last_stat_update_time                  ;
	OmsT_Bgutil_Routed_State*			inbound_bgutil_routed_state_ptr                 ;
	double	                 		inbound_last_stat_update_time                   ;
	double	                 		shared_mode_load_gran                           ;
	Stathandle	             		llm_pkt_discard_stathandle                      ;
	int	                    		lan_perf_table_max_index                        ;
	LlmT_Lan_Perf_Data_Record*			shared_llm_perf_table_ptr                       ;
	OmsT_Bkg_Util_Queue_Info *			bkg_util_shared_q_info_ptr                      ;
	double	                 		total_lan_load                                  ;	/* Total load experienced by this LAN. It consists of static  */
	                        		                                                	/* background utilization, routed background utilization, and */
	                        		                                                	/* explicit traffic load.                                     */
	double	                 		previous_packet_service_cmpl_time               ;
	LlmT_Lan_Perf_Adj_Table*			perf_adjustment_table_ptr                       ;
	double	                 		last_bin_avg_pkt_size                           ;
	double	                 		this_bin_pkt_size_counter                       ;
	double	                 		this_bin_pkt_counter                            ;
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Handle to the pool of MAC addresses. */
	Sbhandle	               		reassembly_buffer                               ;	/* Reassembly buffer for packet segments that were segmented */
	                        		                                                	/* by the multi-protocol switch                              */
	int	                    		min_long_interval                               ;	/* Minimum duration for a background traffic modeling period */
	                        		                                                	/* in units of mean packet interarrival time, for which we   */
	                        		                                                	/* partially use analytical modeling approach.               */
	int	                    		micro_sim_duration                              ;	/* Duration of the final part of the background utilization */
	                        		                                                	/* modeling period in units of mean interarrival time, for  */
	                        		                                                	/* which we use micro-sim modeling approach.                */
	Objid	                  		mac_comp_objid                                  ;	/* A compound attribute having all LAN mac parameters */
	Objid	                  		mac_attr_objid                                  ;	/* The objid that corresponds to LAN mac parameters */
	Boolean	                		static_bgutil_present                           ;
	Boolean	                		static_bgutil_checked                           ;
	} llm_mac_state;

#define my_address              		op_sv_ptr->my_address
#define own_id                  		op_sv_ptr->own_id
#define own_node_objid          		op_sv_ptr->own_node_objid
#define own_prohandle           		op_sv_ptr->own_prohandle
#define intrpt_type             		op_sv_ptr->intrpt_type
#define intrpt_code             		op_sv_ptr->intrpt_code
#define llc_iciptr              		op_sv_ptr->llc_iciptr
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define lan_mac_type            		op_sv_ptr->lan_mac_type
#define num_wkstn               		op_sv_ptr->num_wkstn
#define my_lanhandle            		op_sv_ptr->my_lanhandle
#define instrm_from_arp         		op_sv_ptr->instrm_from_arp
#define outstrm_to_arp          		op_sv_ptr->outstrm_to_arp
#define instrm_to_ext_mem_map_ptr		op_sv_ptr->instrm_to_ext_mem_map_ptr
#define outstrm_to_ext_mem_map_ptr		op_sv_ptr->outstrm_to_ext_mem_map_ptr
#define external_mem_count      		op_sv_ptr->external_mem_count
#define internal_mem_count      		op_sv_ptr->internal_mem_count
#define device_count            		op_sv_ptr->device_count
#define lan_technology          		op_sv_ptr->lan_technology
#define switching_speed         		op_sv_ptr->switching_speed
#define bgutil_objid            		op_sv_ptr->bgutil_objid
#define interframe_gap          		op_sv_ptr->interframe_gap
#define input_port_server_status		op_sv_ptr->input_port_server_status
#define sw_proc_server_status   		op_sv_ptr->sw_proc_server_status
#define output_port_server_status		op_sv_ptr->output_port_server_status
#define input_port_lptr         		op_sv_ptr->input_port_lptr
#define sw_proc_lptr            		op_sv_ptr->sw_proc_lptr
#define output_port_lptr        		op_sv_ptr->output_port_lptr
#define ip_frag_struct_ptr      		op_sv_ptr->ip_frag_struct_ptr
#define remote_device_table_lptr		op_sv_ptr->remote_device_table_lptr
#define remote_device_table_size		op_sv_ptr->remote_device_table_size
#define bcast_capable_ext_mem_table_lptr		op_sv_ptr->bcast_capable_ext_mem_table_lptr
#define bcast_capable_ext_mem_table_size		op_sv_ptr->bcast_capable_ext_mem_table_size
#define min_mac_addr            		op_sv_ptr->min_mac_addr
#define max_mac_addr            		op_sv_ptr->max_mac_addr
#define llm_mac_trace_active    		op_sv_ptr->llm_mac_trace_active
#define ete_delay_stathandle    		op_sv_ptr->ete_delay_stathandle
#define inbound_bps_stathandle  		op_sv_ptr->inbound_bps_stathandle
#define inbound_pps_stathandle  		op_sv_ptr->inbound_pps_stathandle
#define local_bps_stathandle    		op_sv_ptr->local_bps_stathandle
#define local_pps_stathandle    		op_sv_ptr->local_pps_stathandle
#define outbound_bps_stathandle 		op_sv_ptr->outbound_bps_stathandle
#define outbound_pps_stathandle 		op_sv_ptr->outbound_pps_stathandle
#define through_bps_stathandle  		op_sv_ptr->through_bps_stathandle
#define through_pps_stathandle  		op_sv_ptr->through_pps_stathandle
#define my_bgutil_info_ptr      		op_sv_ptr->my_bgutil_info_ptr
#define packet_loss_ratio       		op_sv_ptr->packet_loss_ratio
#define media_cont_delay        		op_sv_ptr->media_cont_delay
#define shared_llm_queue_lptr   		op_sv_ptr->shared_llm_queue_lptr
#define shared_llm_queue_size   		op_sv_ptr->shared_llm_queue_size
#define last_bin_end_time       		op_sv_ptr->last_bin_end_time
#define windowed_load_bps_stathandle		op_sv_ptr->windowed_load_bps_stathandle
#define this_bin_bit_load       		op_sv_ptr->this_bin_bit_load
#define this_bin_pksize_total   		op_sv_ptr->this_bin_pksize_total
#define this_bin_pkcount        		op_sv_ptr->this_bin_pkcount
#define last_bin_avg_pksize     		op_sv_ptr->last_bin_avg_pksize
#define contention_delay_dhandle		op_sv_ptr->contention_delay_dhandle
#define llm_mac_busy            		op_sv_ptr->llm_mac_busy
#define shared_bgutil_routed_state_ptr		op_sv_ptr->shared_bgutil_routed_state_ptr
#define pk_count_for_stat_update		op_sv_ptr->pk_count_for_stat_update
#define pk_size_accum_for_stat_update		op_sv_ptr->pk_size_accum_for_stat_update
#define local_bgutil_routed_state_ptr		op_sv_ptr->local_bgutil_routed_state_ptr
#define local_last_stat_update_time		op_sv_ptr->local_last_stat_update_time
#define through_bgutil_routed_state_ptr		op_sv_ptr->through_bgutil_routed_state_ptr
#define through_last_stat_update_time		op_sv_ptr->through_last_stat_update_time
#define outbound_bgutil_routed_state_ptr		op_sv_ptr->outbound_bgutil_routed_state_ptr
#define outbound_last_stat_update_time		op_sv_ptr->outbound_last_stat_update_time
#define inbound_bgutil_routed_state_ptr		op_sv_ptr->inbound_bgutil_routed_state_ptr
#define inbound_last_stat_update_time		op_sv_ptr->inbound_last_stat_update_time
#define shared_mode_load_gran   		op_sv_ptr->shared_mode_load_gran
#define llm_pkt_discard_stathandle		op_sv_ptr->llm_pkt_discard_stathandle
#define lan_perf_table_max_index		op_sv_ptr->lan_perf_table_max_index
#define shared_llm_perf_table_ptr		op_sv_ptr->shared_llm_perf_table_ptr
#define bkg_util_shared_q_info_ptr		op_sv_ptr->bkg_util_shared_q_info_ptr
#define total_lan_load          		op_sv_ptr->total_lan_load
#define previous_packet_service_cmpl_time		op_sv_ptr->previous_packet_service_cmpl_time
#define perf_adjustment_table_ptr		op_sv_ptr->perf_adjustment_table_ptr
#define last_bin_avg_pkt_size   		op_sv_ptr->last_bin_avg_pkt_size
#define this_bin_pkt_size_counter		op_sv_ptr->this_bin_pkt_size_counter
#define this_bin_pkt_counter    		op_sv_ptr->this_bin_pkt_counter
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle
#define reassembly_buffer       		op_sv_ptr->reassembly_buffer
#define min_long_interval       		op_sv_ptr->min_long_interval
#define micro_sim_duration      		op_sv_ptr->micro_sim_duration
#define mac_comp_objid          		op_sv_ptr->mac_comp_objid
#define mac_attr_objid          		op_sv_ptr->mac_attr_objid
#define static_bgutil_present   		op_sv_ptr->static_bgutil_present
#define static_bgutil_checked   		op_sv_ptr->static_bgutil_checked

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	llm_mac_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((llm_mac_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

void 
llm_mac_sv_init ()
	{
	Boolean							mode;
	Objid							lan_perf_objid;
	Objid							lan_perf_comp_attr_id;
	char							cont_delay_string [128] = "Unknown";
	

	/**	This procedure initializes the state variables used	**/
	/** to keep track of this LAN module object IDs and to	**/
	/** generate trace/debugging string information.		**/
	FIN (llm_mac_sv_init ());
	
	static_bgutil_present = OPC_FALSE;
	static_bgutil_checked = OPC_FALSE;
	
	/* Set a static flag indicating if there is any routed	*/
	/* background utilization in this simulation.			*/
	if (oms_basetraf_set_bgutil_for_demands())
		{
		do_routed_bgutil = OPC_TRUE; 			
		}
	else
		{
		do_routed_bgutil = OPC_FALSE; 
		}
	
	/* Check for active ODB trace request.	*/
	llm_mac_trace_active = op_prg_odb_ltrace_active ("llm_mac");

	/* 	Get module's own object identifier.		*/
	own_id = op_id_self ();

	/* 	Obtain the node's object identifier.	*/
	own_node_objid = op_topo_parent (own_id);

	/* 	Obtain the process's process handle.	*/
	own_prohandle = op_pro_self ();
  						
	/* 	Get assigned value of total number of	*/
	/*	workstations in a given LAN node. 		*/
	op_ima_obj_attr_get (own_id, "number_of_workstations",	&num_wkstn);

	/* Obtain a handle to the global MAC address	*/
	/* pool to be used in automatic MAC address		*/
	/* assignments.									*/
	oms_aa_handle = oms_aa_address_handle_get ("MAC Addresses", "Address");

	/* Initialize the reassembly buffer -- to be used when this MAC	*/
	/* frame segments (rather than complete packets). This is a		*/
	/* typical condition in a multiprotocol switched environment	*/
	/* (e.g., FDDI frame segments coming to Ethernet layer).		*/
	reassembly_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);

	/*	Get the LAN type.							*/
	op_ima_obj_attr_get (own_id, "LAN_type", &lan_mac_type);

	/* 	Determine whether the operational mode of 	*/
	/* 	the mac is half duplex or full duplex.		*/
	op_ima_obj_attr_get (own_id, "LAN_technology", &mode);
	lan_technology = (mode == OPC_TRUE) ? LlmC_Switched_Lan : LlmC_Shared_Lan;

	/*	Obtain total number of external members		*/
	/*	connected to the LAN node.					*/
	external_mem_count = op_topo_assoc_count (own_node_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_LKDUP);

	/*	Obtain total number of internal members 	*/
	/*	within LAN node.							*/
	internal_mem_count = num_wkstn + EthC_Lan_Num_Servers;

	/*	Set the total device count.					*/
	device_count = external_mem_count + internal_mem_count;

	/*	Allocate memory for Broadcast Capable 		*/
	/*	External Member Table that contains			*/ 	
	/*	information regarding instrm and outstrm 	*/
	/*	for a connected device (e.g., bridge,		*/
	/* 	switch, or a LLM (LAN level model).			*/

	/*  The extra check has been added to prevent   */
	/*  invocation of op_prg_mem_alloc when no bytes*/
	/*  have to be allocated						*/
	if (external_mem_count > 0)
		{
		bcast_capable_ext_mem_table_lptr = (LlmT_Bcast_Capable_Ext_Mem_Info *) 
			op_prg_mem_alloc (external_mem_count * sizeof (LlmT_Bcast_Capable_Ext_Mem_Info));
		bcast_capable_ext_mem_table_size = 0;
		}

	/*	Initialize stream indices to and from ARP.	*/
	instrm_from_arp = -1;
	outstrm_to_arp = -1;

	/*	Create list for storing information 		*/
	/*	like mac address, instrm and outstrm for 	*/
	/*	remote devices connected to the LAN via 	*/
	/*	connected device.							*/
	remote_device_table_lptr = op_prg_list_create ();

	/*	Initialize the remote table size.			*/
	remote_device_table_size = 0;

	/*	Check the lan technology	*/
	switch (lan_technology)
		{
		case LlmC_Shared_Lan:
			{
			/*	Create common queue for storing packets that arrive	*/
			/* 	either from internal or external member.			*/
			shared_llm_queue_lptr = op_prg_list_create ();

			/* Create information elements to model background traffic	*/
			/* effect on explicit traffic, if specified.				*/
			bkg_util_shared_q_info_ptr = (OmsT_Bkg_Util_Queue_Info *) 
				op_prg_mem_alloc (sizeof (OmsT_Bkg_Util_Queue_Info));

			shared_bgutil_routed_state_ptr = OPC_NIL; 	
			
			/*	Initialize variables used for collecting 	*/
			/*	the statistics.								*/
			last_bin_end_time = 0.0;
			this_bin_bit_load = 0.0;
			this_bin_pksize_total = 0.0;
			this_bin_pkcount = 0.0;

			/*	Initialize the queue size.		*/
			shared_llm_queue_size = 0;

			/*	Initialize the contention delay and packet loss ratio	*/
			/*	based on the modeled LAN type.							*/
			switch (lan_mac_type)
				{
				case LlmC_10BaseT:
				case LlmC_100BaseT:
				case LlmC_1000BaseX:
					{
					/*	Obtain the mode for computing packet loss ratio and contention delay.	*/
					op_ima_obj_attr_get (own_id, "eth_lan_performance", &lan_perf_objid);
					lan_perf_comp_attr_id = op_topo_child (lan_perf_objid, OPC_OBJTYPE_GENERIC, 0);
					op_ima_obj_attr_get (lan_perf_comp_attr_id, "Delay", cont_delay_string);
					op_ima_obj_attr_get (lan_perf_comp_attr_id, "Packet Loss Ratio", &packet_loss_ratio);

					/*	Load distribution to compute contention delay, if	*/
					/*	the delay specification id other than "Load Based."	*/
					if (strcmp (cont_delay_string, "Load Based") == 0)
						{
						/* The service time for servicing packets is based	*/
						/* on performance table lookup.						*/
						media_cont_delay = LlmC_Cont_Delay_Load_Based;

						/*	Build the lan performance table from data tables.	*/
						llm_lan_performance_table_build (lan_mac_type, device_count, 
							&shared_mode_load_gran, &lan_perf_table_max_index,
							&shared_llm_perf_table_ptr);

						/* Since the above performance tables are built using	*/
						/* a single value for packet size, built an adjustment	*/
						/* table to approximately correct the contention delay	*/
						/* and packet loss ratio values for different packets.	*/
						perf_adjustment_table_ptr = llm_lan_performance_adjustment_table_build (lan_mac_type);

						break;
						}
					else
						{
						/* The service time for servicing packets is based	*/
						/* attribute value specificaiotn.					*/
						media_cont_delay = LlmC_Cont_Delay_Attr_Based;

						/* Determine and load the distribution specified	*/
						/* computing contention delay.						*/
						if (strcmp (cont_delay_string, "None") == 0)
							{
							contention_delay_dhandle = oms_dist_load ("constant", 0.0, 0.0);
							}
						else
							{
							contention_delay_dhandle = oms_dist_load_from_string (cont_delay_string);
							}

						/* Check if packet loss ratio is set as load based.	*/
						/* IF yes, then we simply set the packet loss ratio	*/
						/* as 0.0. This can be changed later, if desired.	*/
						if (packet_loss_ratio == LlmC_Pkt_Loss_Ratio_Load_Based)
							{
							packet_loss_ratio = LlmC_Load_Based_Packet_Loss;
							}
						}

					break;
					}

				/* For FDDI and TR LANs, we will use pre-determined media	*/
				/* access delay and delay distributions.					*/
				case LlmC_FDDI:
				case LlmC_Token_Ring_4Mbps:
				case LlmC_Token_Ring_16Mbps:
					{
					/* We are using attribute based performance modeling	*/
					/* for these technologies.								*/
					media_cont_delay = LlmC_Cont_Delay_Attr_Based;
					packet_loss_ratio = 0.0;

					/*	Obtain the mode for computing packet loss ratio and contention delay.	*/
					op_ima_obj_attr_get (own_id, "ring_lan_performance", &lan_perf_objid);
					lan_perf_comp_attr_id = op_topo_child (lan_perf_objid, OPC_OBJTYPE_GENERIC, 0);
    				
					/* Obtain the DELAY attribute as a string and parse for values and distribution */
					op_ima_obj_attr_get (lan_perf_comp_attr_id, "Delay", cont_delay_string);
					if (strcmp (cont_delay_string, "None") == 0)
						{
						contention_delay_dhandle = oms_dist_load ("constant", 0.0, 0.0);
						}
					else
						{
						contention_delay_dhandle = oms_dist_load_from_string (cont_delay_string);
						}

					break;
					}

				default:
					break;
				}
			}

		case LlmC_Switched_Lan:
			{
			/* 	Obtain the Switching rate which determines 	*/
			/* 	at which packets are serviced by the 		*/
			/*	switched LAN.							 	*/
			op_ima_obj_attr_get (own_id, "switching_speed", &switching_speed);

			/*	Create a  list for storing ip fragments		*/
			/*	generated by internal members of this LAN. 	*/
			llm_mac_ip_frag_struct_create ();

			break;
			}
		
		default:
			break;
		}

	FOUT;
	}


static void
llm_mac_bgutil_info_init ()
	{
	/** Initializes variables ralted to backgroung utilization	**/
	/** modeling.												**/
	FIN (llm_mac_bgutil_info_init ());

	/*	Obtain background utilization which is specified using the 	*/
	/*  background utilization model attribute.						*/
	op_ima_obj_attr_get (own_id, "background utilization", &bgutil_objid);
		
	/*	Call procedure to obtain background 		*/
	/*	utilization handle that contains information*/
	/* 	like background utilization specification, 	*/
	my_bgutil_info_ptr = oms_bkg_util_info_get (bgutil_objid);

	/* Initialize the state required for stat updated tracking of 	*/
    /* background traffic. The traffic flows in these  tables are   */
    /* serviced at line rate (bps) 									*/
	local_bgutil_routed_state_ptr = OPC_NIL; 
	local_last_stat_update_time = 0;
	through_bgutil_routed_state_ptr = OPC_NIL; 
	through_last_stat_update_time = 0;
	outbound_bgutil_routed_state_ptr = OPC_NIL; 
	outbound_last_stat_update_time = 0;
	inbound_bgutil_routed_state_ptr = OPC_NIL; 
	inbound_last_stat_update_time = 0;
	
	/* Initialize the parameters that define the	*/
	/* approach used for background utilization		*/
	/* modeling (analytical vs. micro-simulation).	*/
	llm_mac_bkg_util_config_info_init ();

	FOUT;
	}


void
llm_llc_ici_create ()
	{
	/**	Based on the specified LAN type, creates an		**/
	/**	interface control information (ICI) structure	**/
	/**	for communication of parameters with the higher	**/
	/**	layer.											**/
	FIN (llm_llc_ici_create ());

	switch (lan_mac_type)
		{
		case LlmC_10BaseT:
		case LlmC_100BaseT:
		case LlmC_1000BaseX:
			{
			/* This is an ethernet-based LAN.			*/
			llc_iciptr = op_ici_create ("eth_mac_ind");
			if (llc_iciptr == OPC_NIL)
				{
				llm_mac_error ("Unable to create ICI for communication with LLC.", OPC_NIL, OPC_NIL);
				}

			break;
			}

		case LlmC_FDDI:
			{
			/*  This is an fddi-based LAN.			*/
			llc_iciptr = op_ici_create ("fddi_mac_ind");
			if (llc_iciptr == OPC_NIL)
				{
				llm_mac_error ("Unable to create ICI for communication with LLC.", OPC_NIL, OPC_NIL);
				}

			break;
			}

		case LlmC_Token_Ring_4Mbps:
		case LlmC_Token_Ring_16Mbps:
			{
			/*  This is an ethernet-based LAN.			*/
			llc_iciptr = op_ici_create ("tr_mac_ind");
			if (llc_iciptr == OPC_NIL)
				{
				llm_mac_error ("Unable to create ICI for communication with LLC.", OPC_NIL, OPC_NIL);
				}

			break;
			}

		default:
			{
			/*	No ICIs needed for other LAN types.		*/
			break;
			}
		}		

	FOUT;
	}

void 
llm_mac_statistics_init ()
	{
	/**	This procedure initializes the statistic	**/
	/**	handles used to collect statistics.			**/
	FIN (llm_mac_statistics_init ());

	ete_delay_stathandle    = op_stat_reg ("LAN.Delay (sec)",                    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	inbound_bps_stathandle  = op_stat_reg ("LAN.Inbound Traffic (bits/sec)",     OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	inbound_pps_stathandle  = op_stat_reg ("LAN.Inbound Traffic (packets/sec)",  OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_bps_stathandle    = op_stat_reg ("LAN.Local Traffic (bits/sec)",       OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_pps_stathandle    = op_stat_reg ("LAN.Local Traffic (packets/sec)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	outbound_bps_stathandle = op_stat_reg ("LAN.Outbound Traffic (bits/sec)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	outbound_pps_stathandle = op_stat_reg ("LAN.Outbound Traffic (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	through_bps_stathandle  = op_stat_reg ("LAN.Through Traffic (bits/sec)",     OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	through_pps_stathandle  = op_stat_reg ("LAN.Through Traffic (packets/sec)",  OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);

	/* Statistics related to shared LAN mode of operation.	*/	
	if (lan_technology == LlmC_Shared_Lan)
		{
		windowed_load_bps_stathandle = op_stat_reg ("LAN.Windowed Load (bits/sec)",      OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
		llm_pkt_discard_stathandle   = op_stat_reg ("LAN.Packet Discards (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
		}

	FOUT;
	}


static void
llm_mac_interface_gap_compute ()
	{
	/** Computes the interface gap delay for ethernet LANs	**/
	/** and the station latency for token ring LANs.		**/
	FIN (llm_mac_interface_gap_compute ());

	/*	Process it based on the LAN type.	*/
    switch (lan_mac_type)
		{
		case LlmC_10BaseT:
		case LlmC_100BaseT:
		case LlmC_1000BaseX:
			{
			/* For ethernet LANs, it is 96 bits.	*/
			interframe_gap = 96.0 / my_lanhandle->lan_speed;
			break;
			}

		case LlmC_FDDI:
			{
			interframe_gap = 0.0;
			break;
			}

		case LlmC_Token_Ring_4Mbps:
			{
			/* For token ring LANs, this parameter is	*/
			/* used to track the station latency which	*/
			/* is set a constant of four bits.			*/
			interframe_gap = 4.0 / my_lanhandle->lan_speed;
			break;
			}

		case LlmC_Token_Ring_16Mbps:
			{
			/* For token ring LANs, this parameter is	*/
			/* used to track the station latency which	*/
			/* is set a constant of four bits.			*/
			interframe_gap = 4.0 / my_lanhandle->lan_speed;
			break;
			}

		default:
			break;
		}

	FOUT;
	}


void
llm_mac_layer_addressing_init ()
	{
	int				integer_mac_address = OMSC_AA_AUTO_ASSIGN;
	/**	Registers the specified MAC address in a model	**/
	/** wide address registry to ensure unique address.	**/
	FIN (llm_mac_layer_addressing_init ());

	/* Get the LAN mac compound attribute objid */
	op_ima_obj_attr_get (own_id, "MAC Parameters", &mac_comp_objid);
	mac_attr_objid = op_topo_child (mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get assigned value for mac address.					*/
	op_ima_obj_attr_get (mac_attr_objid, "Address",	&integer_mac_address);

	/* Resolve this address using the global address pool.	*/
	oms_aa_address_resolve (oms_aa_handle, mac_attr_objid, &integer_mac_address);
	my_address = integer_mac_address;

	/* In case of TR or FDDI LANs, assign a ring ID.		*/
	switch (lan_mac_type)
		{
		case LlmC_FDDI:
			{
			/*	Set the ring identifier on this node.		*/
			op_ima_obj_attr_set (mac_attr_objid, "Ring ID", llm_mac_ring_id);

			/* Increment the ring id so that the next LAN	*/
			/* node gets a new value.						*/
			llm_mac_ring_id++;

			break;
			}

		case LlmC_Token_Ring_4Mbps:
		case LlmC_Token_Ring_16Mbps:
			{
			/*	Set the ring identifier on this node.		*/
			op_ima_obj_attr_set (mac_attr_objid, "Ring ID", llm_mac_ring_id);

			/* Increment the ring id so that the next LAN	*/
			/* node gets a new value.						*/
			llm_mac_ring_id++;

			break;
			}

		default:
			break;
		}		

	FOUT;
	}

void
llm_mac_bkg_util_config_info_init ()
	{
	OmsT_Bgutil_Traf_Config_Info*	bkg_util_config_info_ptr;
	
	/** Initializes the parameters of background	**/
	/** utilization modeling approach by using the	**/
	/** information provided in the network-wide	**/
	/** attribute database. If that information is	**/
	/** not available, then the default values are	**/
	/** used.										**/
	FIN (llm_mac_bkg_util_config_info_init ());
	
	/* Get a handle to the background traffic		*/
	/* configuration information using network-wide	*/
	/* attribute database.							*/
	bkg_util_config_info_ptr = (OmsT_Bgutil_Traf_Config_Info *) oms_data_def_entry_access ("Bgutil Traffic Config", "Bgutil Traffic Config");

	/* Using this handle, determine the long		*/
	/* interval duration and switch time to micro-	*/
	/* sim for background utilization modeling.		*/
	if (bkg_util_config_info_ptr == OPC_NIL)
		{
		/* Apparently the special object is not		*/
		/* included. Then use the default values.	*/
		min_long_interval  = 150;
		micro_sim_duration = 100;
		}
	else
		{
		/* Get the user defined values.				*/
		min_long_interval   = bkg_util_config_info_ptr->long_duration;
		micro_sim_duration  = bkg_util_config_info_ptr->micro_duration;
		}

	/* In case of shared LAN, create the qwait		*/
	/* handle to be used in computing the delay of	*/
	/* LAN's background traffic on explicitly		*/
	/* modeled packets.								*/
	if (lan_technology == LlmC_Shared_Lan)
		{
		bkg_util_shared_q_info_ptr->qwait_handle = 
			op_dist_qwait_gg1_handle_create (0.0, oms_bkg_util_return_lognormal, oms_bgutil_bkg_job_interarrival_compute,
			oms_bkg_util_long_interval_return_work_in_q, 0.0, min_long_interval, micro_sim_duration);
		
		/* Also initialize the fields that will		*/
		/* record the history of the background		*/
		/* traffic packet arrivals for simulation	*/
		/* efficiency purposes.						*/
		bkg_util_shared_q_info_ptr->intarrival_dist_ptr = OPC_NIL;
		bkg_util_shared_q_info_ptr->mean_arrival_rate   = -1.0;
		}
	
	FOUT;
	}	

void
llm_mac_ip_frag_struct_create ()
	{
	/**	Allocate memory for IP fragment strutcure. Create a	**/
	/** list for storing ip fragments arriving from the 	**/
	/**	internal members of this LAN. Initialize list size.	**/
	FIN (llm_mac_ip_frag_struct_create ());
	
	/*	Aloocate memory for IP fragment strutcure.			*/
	ip_frag_struct_ptr = (EthT_Ip_Frag_List *) op_prg_mem_alloc (sizeof (EthT_Ip_Frag_List));
	if (ip_frag_struct_ptr == OPC_NIL)
		llm_mac_error ("Unable to create IP fragment list structure.", OPC_NIL, OPC_NIL);
	
	/*	Create a list for storing IP fragments.	Terminate	*/
	/* 	the simulation if IP fragment list is not created.	*/
	ip_frag_struct_ptr->ip_frag_lptr = op_prg_list_create ();
	if (ip_frag_struct_ptr->ip_frag_lptr == OPC_NIL)
		{
		llm_mac_error ("Unable to create IP fragment list.", OPC_NIL, OPC_NIL);
		}

	/*	Set the initial ip fragment list size to be zero.	*/
	ip_frag_struct_ptr->ip_frag_list_size = 0;

	FOUT;
	}


void
llm_mac_process_register ()
	{
	char	proc_model_name [64];

	/*	This function is called to register itself	*/
	/*	along with some attributes in the model 	*/
	/*	wide process registry.						*/
	FIN (llm_mac_process_register ());

	/* 	Obtain the name of the process.				*/
	op_ima_obj_attr_get (own_id, "process model", proc_model_name);

	/* 	Register this LAN MAC process in the model 	*/
	/*	wide registry 								*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (
		own_node_objid, 
		own_id,
		own_prohandle, 
		proc_model_name);

	/* 	Register additional attributes.				*/
	oms_pr_attr_set (own_process_record_handle,
		"protocol",			OMSC_PR_STRING,		"mac",
		"node_type",		OMSC_PR_STRING,		"lan_mac",
		"wkstn count",		OMSC_PR_NUMBER,		(double) num_wkstn,
		OPC_NIL);

	/*	Indicate that this is a shared LAN.	*/
	if (lan_technology == LlmC_Shared_Lan)
		{
		oms_pr_attr_set (own_process_record_handle,
			"sub_protocol",		OMSC_PR_STRING,		"shared_lan",
			OPC_NIL);
		}

	FOUT;
	}

void
llm_mac_prhandle_attr_set ()
	{
	/*	This function is called to set additonal attributes		*/
	/*	for the process registry record handle for this process	*/
	FIN (llm_mac_prhandle_attr_set ());

	/* 	Register this protocol attribute and the station 		*/
	/*	address of this process into the model-wide registry 	*/
	oms_pr_attr_set (own_process_record_handle,
		"address",			OMSC_PR_INT64,		my_address,
		OPC_NIL);

	FOUT;
	}


void
llm_mac_external_member_update_in_lanhandle (int lan_link_count)
	{
	int							i;
	int							output_strm = -1;
	int							input_strm = -1;
	Objid						in_strm_objid;
	Objid 						out_strm_objid;
	Objid						tx_objid, rcvr_objid, link_objid;
	Objid						dest_tx_objid;
	Objid						dest_strm_objid;
	Objid						mac_objid;
	Objid						ext_mac_comp_objid, ext_mac_attr_objid;
	OpT_Int64					mac_address;
	int							integer_mac_address;
	LlmT_Ext_Mem_Type			ext_mem_type;

	/**	This procedure creates a record for each external member  		**/
	/**	which is associated with the LAN node through a LAN link.		**/
	/**	Also inserts the newly created record into the lan device list.	**/
	/**	Each external member data structure contains information		**/
	/** like device id, device_type, in-stream id, out-stream id, MAC 	**/
	/**	address.  This information is used for routing the packets 		**/
	/**	coming either from within the LAN node or from the members 		**/
	/**	connected to this LAN node. Broadcast capable external member 	**/
	/**	table is also created.											**/
	FIN (llm_mac_external_member_update_in_lanhandle (lan_link_count));

	/*	Create a record for each external member.						*/
	for (i = 0; i < lan_link_count; i++)
		{
		/*	Obtain the link's objid.									*/
		link_objid = op_topo_assoc (own_node_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_LKDUP, i);

		/*	Allocate memory for lan member data structure.				*/
		my_lanhandle->device_list_ptr [i] = (LlmT_Lan_Dev_Record *) op_prg_mem_alloc (sizeof (LlmT_Lan_Dev_Record));

		/*	Set the lan device type and identifier.						*/
		my_lanhandle->device_list_ptr [i]->device_id	= i;
		my_lanhandle->device_list_ptr [i]->device_type 	= LlmC_Lan_Ext_Member;
	
		/*	Determine the index of the incoming stream.					*/
		rcvr_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
		if (op_topo_parent (rcvr_objid) != own_node_objid)
			{
			rcvr_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
			}
		in_strm_objid  = op_topo_assoc (rcvr_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
		op_ima_obj_attr_get (in_strm_objid, "dest stream", &input_strm);
		my_lanhandle->device_list_ptr [i]->instrm = input_strm;

		/*	Determine the index of the outgoing stream.				 	*/
		tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);
		if (op_topo_parent (tx_objid) != own_node_objid)
			{
			dest_tx_objid = tx_objid;
			tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 1);
			}
		else
			{
			dest_tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 1);
			}
		out_strm_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, 0); 
		op_ima_obj_attr_get (out_strm_objid, "src stream", &output_strm);
		my_lanhandle->device_list_ptr [i]->outstrm = output_strm;
																		 
		/* Obtain the object identifier of the stream connecting the 		*/
		/* receiver in the destination module to the destination module.	*/
		dest_strm_objid = op_topo_assoc (dest_tx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, 0);
		mac_objid = op_topo_assoc (dest_strm_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_MODULE, 0);

		/* Check if this is connected to another LAN node. This is  */
		/* an invalid configuration and results in inexplicable     */
		/* behaviour when allowed. Terminate the simulation if any */
		/* of the neighboring nodes is another LAN node.            */
		llm_mac_check_neighbor_configuration (op_topo_parent (mac_objid));

		/* Using the lan member mac objid, obtain the address of each member.*/
		if (op_ima_obj_attr_exists (mac_objid, "MAC Parameters") == OPC_TRUE)
			{
			op_ima_obj_attr_get (mac_objid, "MAC Parameters", &ext_mac_comp_objid);
			ext_mac_attr_objid = op_topo_child (ext_mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get (ext_mac_attr_objid, "Address", &integer_mac_address);
			mac_address = integer_mac_address;
			my_lanhandle->device_list_ptr [i]->mac_addr = mac_address;
			}

		/*	This node (LLM) has information about how to transfer	*/
		/*	(i.e, switch) information between directly connected	*/
		/*	neighbors. However, it does not know how to forward		*/
		/*	information across a connected device (e.g., bridge,	*/
		/*	switch, or a hub)  The technique applied to handle this	*/
		/*	situtaion is that we maintain a table of all neighbors	*/
		/*	who can "potentially" switch this packet correctly.		*/
		/*	For the packet instance where the LLM node cannot find	*/
		/*	a valid destination in its switching table, it will		*/
		/*	broadcast to these neighbors; however when a response	*/
		/*	(or a new request) comes from a device from which this	*/
		/*	node had never heard before, its address and the port	*/
		/*	through which it can be reached is cached.				*/
		ext_mem_type = llm_mac_bcast_capable_ext_mem_table_update (mac_objid, input_strm, output_strm, mac_address);

		/*	Mininmum and maximum addresses are used to speed up				*/
		/*	the search during packet servicing. Initialize minimum and 		*/
		/*	maximum mac addresses.											*/
		if (i == 0)
			{
			min_mac_addr = mac_address;
			max_mac_addr = mac_address;
			}
		else
			{
			/*	If mac address is less then the minimumm mac address, then 	*/
			/*	set minimum mac address equal to the mac address.			*/
			if (mac_address < min_mac_addr)
				{
				min_mac_addr = mac_address;
				}
			else if (mac_address > max_mac_addr)
				{
				/*	Mac address is greater then the maximum mac address,	*/
				/*	then set maximum mac address equal to the mac address.	*/
				max_mac_addr = mac_address;
				}
			}
		}

	/*	Prints debug statement.												*/
	if (llm_mac_trace_active)
		{
		/*	Prints bcast capable external member table.						*/
		llm_mac_bcast_capable_ext_mem_table_print ();
		}
	
	FOUT;
	}


static void
llm_mac_check_neighbor_configuration (Objid neighbor_node_objid)
	{
	List*		proc_record_handle_list_ptr;
	int			record_handle_list_size;
	char		neighbor_node_name [256];
	char		my_node_name [256];

	/** Checks if this is connected to another LAN node or a Hub. This is	**/
	/** an invalid configuration and results in inexplicable simulation		**/
	/** behaviour when allowed. Terminates the simulation if any of the		**/
	/** neighboring nodes is another LAN node or a HUB node.				**/
	FIN (llm_mac_check_neighbor_configuration (neighbor_node_objid));

	/*	Check if the neighbor node is a HUB.	*/
	proc_record_handle_list_ptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
		"node objid",	OMSC_PR_OBJID,	neighbor_node_objid,
		"protocol",		OMSC_PR_STRING,	"eth_hub",
		OPC_NIL);

	/*  Obtain the list size of the discovered processes.       */
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	if (record_handle_list_size == 1)
		{
		/*	Obtain the name of the connected node.						*/
		op_ima_obj_attr_get (neighbor_node_objid, "name", neighbor_node_name);

		/*	Obtain the name of the surronding node.						*/
		op_ima_obj_attr_get (own_node_objid, "name", my_node_name);

		/*	Generate a simulation log message when the connected node 	*/
		/*	is not a valid device.										*/
		llm_mac_invalid_conn_dev_log_write (neighbor_node_name, my_node_name);

		/*	This is a HUB. Terminate the simulation as HUB can not be	*/
		/*	connected to the LAN node.									*/
		llm_mac_error (" Reason: LAN node cannot be connected to shared media.", 
			   " Solution: Alternate devices that can be connected to the ",
			   " LAN node are Router, Switch, Bridge, Workstation or Server.");

		FOUT;
		}

	/*  Deallocate no longer needed process registry        */
	/*  information.                                        */
	while (op_prg_list_size (proc_record_handle_list_ptr))
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (proc_record_handle_list_ptr);

	/* Now check if the neighboring node is a LAN node.	*/
	proc_record_handle_list_ptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
		"node objid",	OMSC_PR_OBJID,	neighbor_node_objid,
		"node_type",		OMSC_PR_STRING,	"lan_mac",
		OPC_NIL);

	/*  Obtain the list size of the discovered processes.       */
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	if (record_handle_list_size == 1)
		{
		/*	Obtain the name of the connected node.						*/
		op_ima_obj_attr_get (neighbor_node_objid, "name", neighbor_node_name);

		/*	Obtain the name of the surronding node.						*/
		op_ima_obj_attr_get (own_node_objid, "name", my_node_name);

		/*	Generate a simulation log message when the connected node 	*/
		/*	is not a valid device.										*/
		llm_mac_invalid_conn_dev_log_write (neighbor_node_name, my_node_name);

		/*	Terminate the simulation as LAN can not be	*/
		/*	connected to the LAN node.					*/
		llm_mac_error (" Reason: LAN nodes cannot be connected to another", 
			   "  LAN node. Alternate devices that can be connected to the ",
			   "  LAN node are Router, Switch, Bridge, Workstation or Server.");

		FOUT;
		}

	/*  Deallocate no longer needed process registry        */
	/*  information.                                        */
	while (op_prg_list_size (proc_record_handle_list_ptr))
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (proc_record_handle_list_ptr);

	FOUT;
	}


LlmT_Ext_Mem_Type
llm_mac_bcast_capable_ext_mem_table_update (Objid ext_mem_mac_id, int input_strm, int output_strm, OpT_Int64 mac_address)
	{
	Objid						ext_mem_node_objid;
	LlmT_Ext_Mem_Type			external_member_type;
	List*						proc_record_handle_list_ptr;
	int							record_handle_list_size;
	
	/**	Creates and inserts a record in the broadcast capable	**/
	/** external member table if the external member is a 		**/
	/**	connected device(e.g.,bridge, switch, or a LLM node)	**/
	FIN (llm_mac_bcast_capable_ext_mem_table_update (ext_mem_mac_id, input_strm, output_strm, mac_address));

	/*	Get external member's node object identifier.			*/
	ext_mem_node_objid = op_topo_parent (ext_mem_mac_id);

	/*	Find out the if the external member is a connected 		*/
	/*	device from model wide process registry.				*/
	proc_record_handle_list_ptr = op_prg_list_create ();

	/*	Check if external member is a llm node, or a bridge 	*/
	/*	or a hub.												*/
	if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, 
		"node objid",	OMSC_PR_OBJID,		ext_mem_node_objid, 
		"node_type", 	OMSC_PR_STRING, 	"lan_mac", 
		OPC_NIL) == OPC_COMPCODE_SUCCESS)
		{
		/*	This is a LLM node.									*/
		external_member_type = LlmC_Ext_Mem_Llm;
		}
	else if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, 
		"node objid",	OMSC_PR_OBJID,		ext_mem_node_objid, 
		"protocol", 	OMSC_PR_STRING, 	"bridge", 
		OPC_NIL) == OPC_COMPCODE_SUCCESS ||
		oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, 
		"node objid",	OMSC_PR_OBJID,		ext_mem_node_objid, 
		"protocol", 	OMSC_PR_STRING, 	"mac", 
		"mac_type", 	OMSC_PR_STRING, 	"docsis",
		OPC_NIL) == OPC_COMPCODE_SUCCESS)
		{
		/*	This is a Bridge or a DOCSIS cable modem			*/
		external_member_type = LlmC_Ext_Mem_Bridge;
		}
	else if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, 
		"node objid",	OMSC_PR_OBJID,		ext_mem_node_objid, 
		"protocol", 	OMSC_PR_STRING, 	"eth_hub", 
		OPC_NIL) == OPC_COMPCODE_SUCCESS)  
		{
		/*	Generate a simulation log message when the 			*/
		/*	connected node is a HUB.							*/
		llm_mac_hub_conn_log_write ();

		/*	This is a HUB. Terminate the simulation as HUB can 	*/
		/*	not be connected to the LAN node.					*/
		llm_mac_error (" Reason: HUB cannot be connected to the LAN node.", 
					   " Solution: Alternate devices that can be connected to the ",
					   "           LAN node are Router, Switch, LAN node, Workstation or Server.");
		}
	else
		{
		/*	This is not a connected device.						*/
		external_member_type = LlmC_Ext_Mem_Unspec;
		}

	/*	Obtain the list size of the discovered processes.		*/
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);

	if (record_handle_list_size > 0)
		{
		/*	Set external member type, instrm and outsrm.		*/
		bcast_capable_ext_mem_table_lptr [bcast_capable_ext_mem_table_size].ext_mem_type	 = external_member_type;
		bcast_capable_ext_mem_table_lptr [bcast_capable_ext_mem_table_size].ext_mem_instrm	 = input_strm;
		bcast_capable_ext_mem_table_lptr [bcast_capable_ext_mem_table_size].ext_mem_outstrm  = output_strm;
		bcast_capable_ext_mem_table_lptr [bcast_capable_ext_mem_table_size].ext_mem_mac_addr = mac_address;

		/*	Increment broadcast capable external member 		*/
		/*	table size.											*/
		bcast_capable_ext_mem_table_size++;

		/* 	Deallocate no longer needed process registry 		*/
		/*	information.										*/
		while (op_prg_list_size (proc_record_handle_list_ptr))
			op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (proc_record_handle_list_ptr);
		}

	FRET (external_member_type);
	}								


void
llm_mac_sw_specific_list_create ()
	{
	int								i;

	/**	This function is called when this node is acting as a 	**/
	/**	switched LAN. Create and initialize the input port, 	**/
	/**	switch processing and output port lists.				**/
	FIN (llm_mac_sw_specific_list_create ());

	/*	Allocate memory for input port list .					*/
	input_port_lptr = (EthT_Sw_Lan_Dev_Record **) op_prg_mem_alloc (device_count * sizeof (EthT_Sw_Lan_Dev_Record*));

	/*	Allocate memory for switch processing list.				*/
	sw_proc_lptr = (EthT_Sw_Lan_Dev_Record **) op_prg_mem_alloc (device_count * sizeof (EthT_Sw_Lan_Dev_Record*));

	/*	Allocate memory for outport port list .					*/
	output_port_lptr = (EthT_Sw_Lan_Dev_Record **) op_prg_mem_alloc (device_count * sizeof (EthT_Sw_Lan_Dev_Record*));

	/*	Initialize three lists.									*/
	for (i = 0; i < device_count; i++)
		{
		input_port_lptr [i]		= (EthT_Sw_Lan_Dev_Record* ) op_prg_mem_alloc (sizeof (EthT_Sw_Lan_Dev_Record));
		sw_proc_lptr [i] 		= (EthT_Sw_Lan_Dev_Record* ) op_prg_mem_alloc (sizeof (EthT_Sw_Lan_Dev_Record));
		output_port_lptr [i]	= (EthT_Sw_Lan_Dev_Record* ) op_prg_mem_alloc (sizeof (EthT_Sw_Lan_Dev_Record));

		/*	Allocate memory to model background utilization.	*/
		input_port_lptr [i]->bkg_util_q_info_ptr  = (OmsT_Bkg_Util_Queue_Info *) op_prg_mem_alloc (sizeof (OmsT_Bkg_Util_Queue_Info));
		sw_proc_lptr [i]->bkg_util_q_info_ptr     = (OmsT_Bkg_Util_Queue_Info *) op_prg_mem_alloc (sizeof (OmsT_Bkg_Util_Queue_Info));
		output_port_lptr [i]->bkg_util_q_info_ptr = (OmsT_Bkg_Util_Queue_Info *) op_prg_mem_alloc (sizeof (OmsT_Bkg_Util_Queue_Info));

		input_port_lptr [i]->bgutil_routed_state_ptr = OPC_NIL;
		sw_proc_lptr [i]->bgutil_routed_state_ptr = OPC_NIL;
		output_port_lptr [i]->bgutil_routed_state_ptr = OPC_NIL;
		
		/*	Initialize input port list record for each device.	*/
		input_port_lptr [i]->q_size								  = 0;
		input_port_lptr [i]->queue								  = op_prg_list_create ();
		input_port_lptr [i]->bkg_util_q_info_ptr->qwait_handle 	  = 
			op_dist_qwait_gg1_handle_create (0.0, oms_bkg_util_return_constant, oms_bgutil_bkg_job_interarrival_compute,
			oms_bkg_util_long_interval_return_work_in_q, 0.0, min_long_interval, micro_sim_duration);
		input_port_lptr [i]->bkg_util_q_info_ptr->proc_time_accum     = 0;
		input_port_lptr [i]->bkg_util_q_info_ptr->pk_count 		      = 0;
		input_port_lptr [i]->bkg_util_q_info_ptr->intarrival_dist_ptr = OPC_NIL;
		input_port_lptr [i]->bkg_util_q_info_ptr->mean_arrival_rate   = -1.0;

		/*	Initialize sw proc list record for each device.		*/
		sw_proc_lptr [i]->q_size							 	= 0;
		sw_proc_lptr [i]->queue									= op_prg_list_create ();
		sw_proc_lptr [i]->bkg_util_q_info_ptr->qwait_handle     = 
			op_dist_qwait_gg1_handle_create (0.0, oms_bkg_util_return_constant, oms_bgutil_bkg_job_interarrival_compute,
			oms_bkg_util_long_interval_return_work_in_q, 0.0, min_long_interval, micro_sim_duration);
		sw_proc_lptr [i]->bkg_util_q_info_ptr->proc_time_accum     = 0;
		sw_proc_lptr [i]->bkg_util_q_info_ptr->pk_count 		   = 0;
		sw_proc_lptr [i]->bkg_util_q_info_ptr->intarrival_dist_ptr = OPC_NIL;
		sw_proc_lptr [i]->bkg_util_q_info_ptr->mean_arrival_rate   = -1.0;

		/*	Initialize output port list record for each device.	*/
		output_port_lptr [i]->q_size							   = 0;
		output_port_lptr [i]->queue								   = op_prg_list_create ();
		output_port_lptr [i]->bkg_util_q_info_ptr->qwait_handle	   = 
			op_dist_qwait_gg1_handle_create (0.0, oms_bkg_util_return_constant, oms_bgutil_bkg_job_interarrival_compute,
			oms_bkg_util_long_interval_return_work_in_q, 0.0, min_long_interval, micro_sim_duration);
		output_port_lptr [i]->bkg_util_q_info_ptr->proc_time_accum     = 0;
		output_port_lptr [i]->bkg_util_q_info_ptr->pk_count 		   = 0;
		output_port_lptr [i]->bkg_util_q_info_ptr->intarrival_dist_ptr = OPC_NIL;
		output_port_lptr [i]->bkg_util_q_info_ptr->mean_arrival_rate   = -1.0;
		}

	FOUT;
	}


LlmT_Queue_Id
llm_mac_pkt_arrival_handle ()
	{
	Packet*			lan_pkptr;
	int				instrm_index = 0;
	LlmT_Queue_Id	queue_id = INVALID_QUEUE_INDEX;

	/* 	This procedure is called to accept a packet arriving 	*/
	/*	either from within or from outside of this LAN node.	*/
	FIN (llm_mac_pkt_arrival_handle ());

	/*	Obtain the stream index on which packet has arrived  	*/
	instrm_index = op_intrpt_strm ();

	/*	Obtain the arriving packet.								*/
	lan_pkptr = op_pk_get (instrm_index);
	if (lan_pkptr == OPC_NIL)
		{
		llm_mac_error ("Unable to get incoming packet in the LAN node.", OPC_NIL, OPC_NIL);
		}

	/*	Match the instrm index with the strm id of the stream	*/
	/* 	connected between "arp" module and the "LAN" module.	*/
	if (instrm_index == instrm_from_arp)
		{
		/*	Packet has arrived from higher layer in this node. 	*/
		/*	Call procedure to insert the packet in the queue 	*/
		/*	based on internal device which generated this		*/
		/*	packet. Returns queue index.						*/
		queue_id = llm_mac_int_mem_pkt_arrival_handle (lan_pkptr);
		}
	else
		{
		/*	Packet has arrived from a member of this LAN		*/
		/*	Call procedure to place the packet into the  		*/
		/*	queue based on the strm index on which the 			*/
		/*	packet has arrived.									*/
		queue_id = llm_mac_ext_mem_pkt_arrival_handle (lan_pkptr, instrm_index);
		}

	FRET (queue_id);
	}


LlmT_Queue_Id
llm_mac_int_mem_pkt_arrival_handle (Packet*	llc_pkptr)
	{
	Packet*			pkptr;
	EthT_Int_Mem_Id	int_mem_id = EthC_Int_Mem_Id_Unspec;
	LlmT_Queue_Id	q_index = INVALID_QUEUE_INDEX;
	OpT_Int64		dest_addr; 
	int				protocol_type = OPC_INT_UNDEF;	
	int				i, max_ip_frag_list_size;
	
	/* 	This procedure is called to accept an 					*/
	/* 	arriving packet from the higher layer (LLC)			 	*/
	FIN (llm_mac_int_mem_pkt_arrival_handle (llc_pkptr));

	/*	Call procedure to extract information like dest address	*/
	/* 	and protocol typefrom the ICI from higher layer.		*/
	llm_mac_llc_pkt_info_obtain (llc_pkptr, &dest_addr, &protocol_type);

	/*	Obtain wkstn identifier for the internal member that has*/
	/*	generated this packet. 									*/
	llm_mac_int_mem_id_find (llc_pkptr, &int_mem_id);

	/*	Check if a proper internal member identifier was		*/
	/*	obtained.												*/
	if (int_mem_id == EthC_Int_Mem_Id_Unspec)
		{
		llm_mac_error ("Unable to find matching internal member identifier.", OPC_NIL, OPC_NIL);
		}

	else if (int_mem_id == EthC_Int_Mem_Id_Ipfrag)
		{
		/*	The packet is an IP fragment. Insert the packet in 	*/
		/*	the IP fragment list. IP fragments wait till the 	*/
		/*	IP datagram is received that contains the			*/
		/*	higher layer packet (e.g., TCP or UDP), all of		*/
		/*	these packets will be assigned the same internal	*/
		/*	member identifier.									*/
		op_prg_list_insert (ip_frag_struct_ptr->ip_frag_lptr, llc_pkptr, OPC_QPOS_TAIL);
		ip_frag_struct_ptr->ip_frag_list_size++;

		FRET (int_mem_id);
		}
	else
		{
		/*	Returns internal member id that has generted the packet	*/
		/*	Obtain the queue index in which packet will be inserted.*/
		/* 	The queue list always has external member queues first.	*/
		q_index = external_mem_count + int_mem_id;

		/*	Check if the IP fragment list contains any IP fragments.*/
		if (ip_frag_struct_ptr->ip_frag_list_size > 0)
			{
			/*	Loop through the list of IP fragments and process	*/
			/*	each ip fragment.									*/
			max_ip_frag_list_size = ip_frag_struct_ptr->ip_frag_list_size;
			for ( i = 0; i < max_ip_frag_list_size ; i++)
				{
				/*	Remove the packet from the ip fragment list.	*/ 
				pkptr = (Packet *)op_prg_list_remove (ip_frag_struct_ptr->ip_frag_lptr, OPC_QPOS_HEAD);
				if (pkptr == OPC_NIL)
					llm_mac_warn ("Unable to retrieve IP fragment from the IP fragments list.", OPC_NIL, OPC_NIL);

				/*	Call function to encapsulte the packet and		*/
				/*	process it appropriately.						*/
				llm_mac_frame_processing (pkptr, q_index, dest_addr, protocol_type);

				/*	Decrement list size.							*/
				ip_frag_struct_ptr->ip_frag_list_size--;
				}
			}

		/*	Call function to encapsulte the packet and enqueue it.		*/
		/*	Note that this code will also be executed when all earlier	*/
		/* 	received IP fragments have been processed as in that case 	*/
		/*	this will be the last IP fragment.							*/
		llm_mac_frame_processing (llc_pkptr, q_index, dest_addr, protocol_type);
		}
		
	FRET (q_index);
	}


void 
llm_mac_frame_processing (Packet* llc_pkptr, LlmT_Queue_Id q_index, OpT_Int64 dest_addr, int protocol_type)
	{
	Packet*					pkptr;

	/**	Create a MAC layer frame and encapsulate the packet that 	**/
	/**	arrived from the higher layer. Set fields like destination 	**/
	/**	address, source address protocol in the packet. Insert in 	**/
	/**	the queue based on the passed value of the queue id.		**/
	FIN (llm_mac_frame_processing (llc_pkptr, q_index, dest_addr, protocol_type));

	/*	Call procedure to encapsulate the packet that arrived from the higher layer.	*/
	pkptr = llm_mac_higher_layer_pkt_encap (llc_pkptr, dest_addr, protocol_type);

	/*	Insert the packet and increment the variable used to	*/
	/*	track the number of packets in this queue.				*/
	op_prg_list_insert (input_port_lptr [q_index]->queue, pkptr, OPC_QPOS_TAIL);
	input_port_lptr [q_index]->q_size++;

	if (llm_mac_trace_active)
		{
		op_prg_odb_print_major ("Packet has arrived in the LAN node.", OPC_NIL, OPC_NIL);
		llm_mac_switched_active_q_info_print (q_index);
		llm_mac_switched_input_port_list_print ();
		}	

	FOUT;
	}


void
llm_mac_int_mem_id_find (Packet* llc_pkptr, EthT_Int_Mem_Id* int_mem_id_ptr)
	{
	char								pk_format [64];

	/**	Decapsulate the packet and get local and remote port 		**/
	/**	information. Get internal member id that generated this 	**/
	/**	packet from the transport connection table. Encapsulate the	**/
	/**	packet and return internal member id.						**/
	FIN (llm_mac_int_mem_id_find (llc_pkptr, int_mem_id_ptr));

	/*	Intialize the internal member identifier.			*/
	*int_mem_id_ptr = EthC_Int_Mem_Id_Unspec;

	/*	Find the format of the packet.						*/
	op_pk_format (llc_pkptr, pk_format);
	if (strcmp (pk_format, "ip_dgram_v4") == 0)
		{
		*int_mem_id_ptr = llm_mac_internal_member_identifier_get (llc_pkptr);
		}
	else
		{
		/*	The packet is not an ip datagram. Assign random 	*/
		/*	queue id based on uniform distribution.				*/
		*int_mem_id_ptr = (EthT_Int_Mem_Id) op_dist_uniform (internal_mem_count);
		}

	FOUT;
	}


EthT_Int_Mem_Id
llm_mac_internal_member_identifier_get (Packet* llc_pkptr)
	{
	EthT_Port_Status					loc_port = EthC_Loc_Port_Unspec;
	EthT_Port_Status					rem_port = EthC_Rem_Port_Unspec;
	EthT_Int_Mem_Id						internal_member_id = EthC_Int_Mem_Id_Unspec;
	LlmT_Trans_Connection_Table_Elem* 	trans_conn_info_ptr;
	Boolean								frag;

	/**	Get the internal member id from the transport 	**/
	/**	connection table based on the remote port and	**/
	/**	local port information contained in the data 	**/
	/**	packet. Data packet is obtained by decapsulating**/
	/** the ip3 datagram packet. If data packet is not 	**/
	/**	tcp or udp segment then the internal membr id 	**/
	/**	is randomly selected from the total number		**/
	/** of workstations.								**/
	FIN (llm_mac_internal_member_identifier_get (llc_pkptr));
	
	/*	Call procedure to obtain local and remote 		*/
	/*	port information from IP datagram.				*/
	llm_mac_port_info_get (llc_pkptr, &loc_port, &rem_port, &frag);

	if (frag)
		internal_member_id = EthC_Int_Mem_Id_Ipfrag;
	else
		{
		if ((loc_port != EthC_Loc_Port_Unspec) && (rem_port != EthC_Rem_Port_Unspec))
			{
			/* This packet is coming from a server application.		*/
			/* If local port is specified for any known application	*/
			/* packet is sent by server.							*/
			if ((loc_port == Rlogin)  || (loc_port == Email)    || (loc_port == Ftp) || 
				(loc_port == Video)    || (loc_port == Database) ||
				(loc_port == Cust_App) || (loc_port == Http) 	||	(loc_port == Voice))
				{
				/*	The packet is sent by the server. 	*/
				/*	There is only one server in the LAN	*/
				/*	node. The server id is equal to the	*/
				/* 	total number of workstations.		*/ 
				internal_member_id = (EthT_Int_Mem_Id)num_wkstn;
				}
			else
				{
				/*	Packet is generated by the client workstation.*/
				trans_conn_info_ptr = llm_trans_conn_record_get (my_lanhandle, loc_port, rem_port);
				if (trans_conn_info_ptr != OPC_NIL)
					{
					internal_member_id = (EthT_Int_Mem_Id) trans_conn_info_ptr->wkstn_id;
					}
				else
					{
					internal_member_id = (EthT_Int_Mem_Id) op_dist_uniform (internal_mem_count);
					}
				}
			}
		else
			{
			/*	This packet is not a tcp or udp segment. Obtain 	*/
			/*	randomly internal member queue index from the total	*/
			/* 	internal member queues.								*/
			internal_member_id = (EthT_Int_Mem_Id) op_dist_uniform (internal_mem_count);
			}
		}

	FRET (internal_member_id);
	}


Boolean
llm_mac_arrival_serviceable (LlmT_Queue_Id q_id_code)
	{
	int						service_start = OPC_FALSE;
	EthT_Sw_Lan_Q_Type		q_type = EthC_Sw_Lan_Q_Type_Unspec;
	LlmT_Queue_Id			active_queue_id = INVALID_QUEUE_INDEX;

	/**	This function find the server state. In case of switched 	**/
	/**	LAN, it checks for the availibility of the input port server**/
	/** and queue size for the given queue index.					**/
	FIN (llm_mac_arrival_serviceable (q_id_code));

	/*	Decode the passed in index code into queue type and queue 	*/
	/*	index identifier.											*/
	llm_mac_queue_index_decode (q_id_code, &q_type, &active_queue_id);

	/*	There are three server lists (input_port, switch proc 	*/
	/*	and output port) in switched LAN node. Check if the 	*/
	/*	server in the input port server list for the given queue*/
	/* 	imdex is idle and has packets waiting to be serviced.	*/
	if ((input_port_server_status [active_queue_id] == EthC_Lan_Idle) && (input_port_lptr [active_queue_id]->q_size > 0))
		{
		/*	Server for the given queue is idle and queue 		*/
		/*	has packets waiting to be serviced.					*/
		service_start = OPC_TRUE;
		}

	FRET (service_start);
	}

	
void 
llm_mac_higher_layer_pkt_send (Packet* lan_pkptr)
	{
	Packet*					llc_pkptr;
	double					ete_delay = 0.0;
	double					creation_time = 0.0;
	Boolean					data_found = OPC_FALSE;

	/**	Incoming packet is decapsulted and sent to higher		**/
	/** layer. ICI is installed. Ethernet frame is destroyed.	**/
	FIN (llm_mac_higher_layer_pkt_send (lan_pkptr));

	/*	Call procedure to decap the packet and install ICI.		*/
	llc_pkptr = llm_mac_higher_layer_pkt_decap (lan_pkptr, &data_found, &creation_time);
   	
	if (data_found == OPC_TRUE)
		{
		/*	Record ETE delay.	*/
		ete_delay = (op_sim_time () - creation_time);
		op_stat_write (ete_delay_stathandle, ete_delay);

		/*	Send the packet to the higher layer.*/
		op_pk_send (llc_pkptr, outstrm_to_arp);
		}

	FOUT;
	}


void
llm_mac_pkt_dest_type_find (Packet* lan_pkptr, EthT_Dest_Type* dest_type_ptr, OpT_Int64* dest_addr_ptr, int* mac_id_ptr)
	{
	int						mac_id;
	OpT_Int64				dest_addr;
	EthT_Frame_Fields*		pk_fd_ptr;

	/** Determine whether this pkt is for internal member	**/
	/**	or external member or is a broadcast packet.		**/
	FIN (llm_mac_pkt_dest_type_find (lan_pkptr, dest_type_ptr, dest_addr_ptr, mac_id_ptr));

	/*	Process based on type of the LAN being modeled.		*/
	switch (lan_mac_type)
        {
        case LlmC_10BaseT:
        case LlmC_100BaseT:
        case LlmC_1000BaseX:
            {
            /* This is an ethernet-based LAN. Obtain the	*/
			/* fields data structure from the packet as		*/
			/* destination address is member of the data 	*/
			/* structure.									*/
			if (op_pk_nfd_access (lan_pkptr, "fields", &pk_fd_ptr) == OPC_COMPCODE_FAILURE)
				{
				llm_mac_error ("Unable to get fields from incoming frame.", OPC_NIL, OPC_NIL);
				}

			/*	Set the destination address.						*/
			*dest_addr_ptr = pk_fd_ptr->dst_addr;

			/* 	Get the ID of the MAC that last sent the packet.	*/
			*mac_id_ptr = pk_fd_ptr->last_sent_mac_id;

			/* Determine whether to accept the packet 				*/
			/* and send it up to the higher layer.					*/
			if (pk_fd_ptr->dst_addr == my_address)
				{
				/* The packet is destined for internal member.		*/
				*dest_type_ptr = EthC_Internal_Member_Addr;
				}
			else if ((pk_fd_ptr->dst_addr == ETH_MAC_BROADCAST_ADDR) || (pk_fd_ptr->dst_addr == BRIDGE_BROADCAST_ADDR))
				{
				/*	Packet is broadcast packet.						*/
				*dest_type_ptr = EthC_Broadcast_Addr;
				}
			else
				{
				/*	This packet is destined for external member.	*/
				*dest_type_ptr = EthC_External_Member_Addr;
				}
		
            break;
            }
 
        case LlmC_FDDI:
            {
			/*  This is an FDDI-based LAN. Obtain destination	*/
			/*	address information from the packet.			*/
			op_pk_nfd_get_int64 (lan_pkptr, "dest_addr", &dest_addr);
			*dest_addr_ptr = dest_addr;
			if (dest_addr == my_address)
				{
				/* The packet is destined for internal member.      */
				*dest_type_ptr = EthC_Internal_Member_Addr;
				}
			else if ((dest_addr == -1) || (dest_addr == BRIDGE_BROADCAST_ADDR))
				{
				/*  Packet is broadcast packet.                     */
				*dest_type_ptr = EthC_Broadcast_Addr;
				}
			else
				{
				/*  This packet is destined for external member.    */
				*dest_type_ptr = EthC_External_Member_Addr;
				}

			/*	Obtain the module which sent this packet. This is	*/
			/*	used to filter the packets that this layer sent.	*/
			op_pk_nfd_get (lan_pkptr, "last_sent_MAC_ID", &mac_id);
			*mac_id_ptr = mac_id;
            break;
            }
 
        case LlmC_Token_Ring_4Mbps:
        case LlmC_Token_Ring_16Mbps:
            {
            /*  This is an token ring-based LAN. Obtain destination	*/
			/*	address information from the packet.				*/
			op_pk_nfd_get_int64 (lan_pkptr, "dest_addr", &dest_addr);
			*dest_addr_ptr = dest_addr;
			if (dest_addr == my_address)
				{
				/* The packet is destined for internal member.      */
				*dest_type_ptr = EthC_Internal_Member_Addr;
				}
			else if ((dest_addr == -1) || (dest_addr == BRIDGE_BROADCAST_ADDR))
				{
				/*  Packet is broadcast packet.                     */
				*dest_type_ptr = EthC_Broadcast_Addr;
				}
			else
				{
				/*  This packet is destined for external member.    */
				*dest_type_ptr = EthC_External_Member_Addr;
				}

			/*	Obtain the module which sent this packet. This is	*/
			/*	used to filter the packets that this layer sent.	*/
			op_pk_nfd_get (lan_pkptr, "last_sent_MAC_ID", &mac_id);
			*mac_id_ptr = mac_id;

            break;
            }
 
        default:
            {
            /*  Unknown LAN type.									*/
            break;
            }
        }

	FOUT;
	}


LlmT_Queue_Id
llm_mac_ext_mem_pkt_arrival_handle (Packet* lan_pkptr, int instrm_index)
	{
	LlmT_Queue_Id				member_id = 0;
	OpT_Int64					dest_addr = -1;
	OpT_Int64					src_addr = -1;
	EthT_Frame_Fields*			pk_fd_ptr;

	/**	This function is called to place the packet in 				**/
	/**	the queue based on the instream on which packet arrived.	**/
	FIN (llm_mac_ext_mem_pkt_arrival_handle (lan_pkptr, intstrm_index));

	/*	Find the external member id based on the stream on 			*/
	/*	which the packet has arrived.								*/
	member_id = instrm_to_ext_mem_map_ptr [instrm_index];

	/*	If LAN node is connected to a device capable of being 		*/
	/*	connected to several other devices, then we need to update	*/
	/*	the remote device table, provided the remote device does	*/
	/*	not currently exists in the table.							*/
	if (bcast_capable_ext_mem_table_size > 0)
		{
		/*	LAN node is connected to atleast one such device.		*/
		/*	Get the destination address. This is done to check if	*/
		/*	the packet is a broadcast packet. Process based on type	*/
		/*	of the LAN being modeled.								*/
		switch (lan_mac_type)
    	    {
			case LlmC_10BaseT:
			case LlmC_100BaseT:
			case LlmC_1000BaseX:
				{
				/* This is an ethernet-based LAN. Obtain the	*/
				/* fields data structure from the packet as		*/
				/* destination address is member of the data 	*/
				/* structure.									*/
				if (op_pk_nfd_access (lan_pkptr, "fields", &pk_fd_ptr) == OPC_COMPCODE_FAILURE)
					{
					llm_mac_error ("Unable to get fields from incoming frame.", OPC_NIL, OPC_NIL);
					}

				/*	Get the destination and source address.		*/
				dest_addr = pk_fd_ptr->dst_addr;
				src_addr  = pk_fd_ptr->src_addr;

				/*	Remote device table is not updated if the packet is a 	*/
				/*	broadcast packet.										*/
				if ((dest_addr != ETH_MAC_BROADCAST_ADDR) && (dest_addr != BRIDGE_BROADCAST_ADDR))
					{
					/*	The packet is not a broadcast packet.				*/
					llm_mac_remote_device_table_update (src_addr, instrm_index);
					}

				break;
				}

 	        case LlmC_FDDI:
    	        {
        	    /*  This is an FDDI-based LAN.        					*/
				/*  This is an token ring-based LAN. Obtain destination	*/
				/*	address information from the packet.				*/
				op_pk_nfd_get_int64 (lan_pkptr, "dest_addr", &dest_addr);
				op_pk_nfd_get_int64 (lan_pkptr, "src_addr", &src_addr);

				/*	Remote device table is not updated if the packet is a 	*/
				/*	broadcast packet.										*/
				if ((dest_addr != -1) && (dest_addr != BRIDGE_BROADCAST_ADDR))
					{
					/*	The packet is not a broadcast packet.				*/
					llm_mac_remote_device_table_update (src_addr, instrm_index);
					}	

            	break;
            	}
 
        	case LlmC_Token_Ring_4Mbps:
        	case LlmC_Token_Ring_16Mbps:
            	{
            	/*  This is an token ring-based LAN. Obtain destination	*/
				/*	address information from the packet.				*/
				op_pk_nfd_get_int64 (lan_pkptr, "dest_addr", &dest_addr);
				op_pk_nfd_get_int64 (lan_pkptr, "src_addr", &src_addr);

				/*	Remote device table is not updated if the packet is a 	*/
				/*	broadcast packet.										*/
				if ((dest_addr != -1) && (dest_addr != BRIDGE_BROADCAST_ADDR))
					{
					/*	The packet is not a broadcast packet.				*/
					llm_mac_remote_device_table_update (src_addr, instrm_index);
					}	
    	        break;
        	    } 
        	default:
            	{
            	/*  Unknown LAN type.									*/
            	break;
            	}
			/* end the switch statement.								*/
			}
		/* End the if statement.										*/
		}

	/*	Stamp the packet in order to record pkt insertion 	*/
	/*	time. This time is used for calculating background 	*/
	/*	utilization delay.									*/
	op_pk_stamp (lan_pkptr);

	switch (lan_technology)
		{
		case LlmC_Switched_Lan:
			{
			/*	Insert the packet and increment the variable used to	*/
			/*	track the number of packets in this queue.				*/
			op_prg_list_insert (input_port_lptr [member_id]->queue,lan_pkptr, OPC_QPOS_TAIL);
			input_port_lptr [member_id]->q_size++;
			  
			break;
			}

		default:
			break;
		}
			
	FRET (member_id);
	}


void
llm_mac_instrm_to_ext_mem_map ()
	{
	int				instrm_count;
	int				max_strm_index;
	int 			i;

	/**	This function creates mapping between instrm and		**/
	/**	external member id.										**/
	FIN (llm_mac_instrm_to_ext_mem_map ());

	/*	Obtain the maximum index of any allocated input stream.	*/
	max_strm_index = op_strm_max_index_in ();

	/*	Obtain total number of instreams in the LAN node.		*/
	instrm_count = op_topo_assoc_count (own_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM);

	/*	Check if all the streams connected from the various		*/
	/*	receivers to this module are contiguous or not. This	*/
	/*	can be found by macthing the maximum stream index to 	*/
	/*	the stream count of the connected streams.				*/
	if (max_strm_index != (instrm_count-1))
		{
		/*	The stream indexes connecting the receivers to	 	*/
		/*	llm_mac module are not contiguous. Generate an 		*/
		/*	error message and terminate the simulation.			*/
		op_sim_end ("Reason: The stream indexes connecting the receivers to the",
					"        llm_mac module are not contiguous - this is a requirement",
					"        for a proper functioning of the model.", "");
		}

	/*	Allocate memory for instrm to external member id map 	*/
	instrm_to_ext_mem_map_ptr = (int *) op_prg_mem_alloc (instrm_count * sizeof (int));

	/*	Loop over external members in the device list.			*/
	for (i = 0; i < external_mem_count; i++)
		{
		instrm_to_ext_mem_map_ptr [my_lanhandle->device_list_ptr [i]->instrm] = i;
		}

	FOUT;
	}


Compcode
llm_mac_ext_mem_table_lookup (OpT_Int64 dest_addr, int* outstrm)
	{
	int								i;

	/*	Finds the outstrm index based on the 				*/
	/*	destination address.								*/
	FIN (llm_mac_ext_mem_table_lookup (dest_addr, outstrm));

	for (i = 0; i < external_mem_count; i++)
		{
		/*	Match the destination address with the lan 		*/
		/*	member entry mac address.						*/
		if (my_lanhandle->device_list_ptr [i]->mac_addr == dest_addr)
			{
			*outstrm = my_lanhandle->device_list_ptr [i]->outstrm;
			FRET (OPC_COMPCODE_SUCCESS);
			}
		}

	FRET (OPC_COMPCODE_FAILURE);
	}


LlmT_Queue_Id
llm_mac_active_queue_find (LlmT_Queue_Id q_id)
	{
	LlmT_Queue_Id					queue_index = INVALID_QUEUE_INDEX;

	/*	Returns queue index based on the lan technology.	*/
	/* 	If the given node is shared lan, it randomly selects*/
	/* 	ths queue that has packets enqueued. Otherwise, it	*/
	/* 	returns the passed in value for queue index.		*/
	FIN (llm_mac_active_queue_find (q_id));

	/*	If this is shared lAN, Obtain the queue which 	*/
	/*	needs to serve packets.							*/
	switch (lan_technology)
		{
		case LlmC_Switched_Lan:
			{
			queue_index = q_id;
		
			break;
			}

		default:
			{
			break;
			}
		}

	FRET (queue_index);
	} 


double
llm_mac_switched_pkt_svc_time_compute (int q_index_code)
	{
	Packet*				pkptr;
	double				service_time = 0.0;
	double				tx_delay = 0.0;
	double				pk_size = 0.0;
	double				pkt_insertion_time = 0.0;
	double				bkg_delay = 0.0;
	int					active_queue_index = 0;
	double				sw_processing_delay = 0.0;
	EthT_Sw_Lan_Q_Type	queue_type = EthC_Sw_Lan_Q_Type_Unspec;

	/**	This function is called if this is a switched LAN. 	**/
	/**	Returns packet service time which is computed based **/
	/*	on the queue type that contains this packet.		**/
	FIN (llm_mac_switched_pkt_svc_time_compute (q_index_code));

	/*	Decode the passed in queue index code to get queue	*/
	/* 	type and queue index that contains the packet.		*/
	llm_mac_queue_index_decode (q_index_code, &queue_type, &active_queue_index);

	/*	Debug statement gives queue index code, queue type 	*/
	/*	and active queue index.								*/
	if (llm_mac_trace_active)
		{
		llm_mac_switched_active_q_info_print (q_index_code);
		}
			
	switch (queue_type)
		{
		case EthC_Sw_Lan_Input_Port_Q:
			{
			/*	This is input port queue. Process the		*/
			/*	packet from the input port queue.			*/
			pkptr = (Packet *) op_prg_list_access (input_port_lptr [active_queue_index]->queue, OPC_LISTPOS_HEAD);

			/*	Determine the packets length (in bits) 	*/
			pk_size = (double) op_pk_total_size_get (pkptr);

			/*	Compute transmission delay. If the packet 	*/
			/*	is from an external member:					*/
			/*  1. For ethernet LANs, we do not need to		*/
			/*     calculate the input port delay as it		*/
			/*     would have already been computed on the	*/
			/*     incoming link.							*/
			/*  2. For FDDI and TR LANs, there is no		*/
			/*     transmission delay modeling on the links	*/
			/*     so we model it as input processing.		*/
			if (active_queue_index < external_mem_count)
				{
				/* This packet is from an external member.	*/
				/* For the switched LANs, the input port is	*/
				/* just used for streams in the input. All	*/
				/* the delays would have been computed at	*/
				/* thge source or on the link.				*/
				tx_delay  = 0.0;
				bkg_delay = 0.0;
				}
			else
				{
				/*	The packet is from an internal member	*/
				/*	Compute the transmission delay based on	*/
				/*	the LAN operating speed.				*/
				tx_delay = llm_tx_delay_compute (my_lanhandle, pk_size);

				/*	Retrive insertion time from the packet.		*/
				pkt_insertion_time = op_pk_stamp_time_get (pkptr);
				
				/* Allocate the bgutil routed state, if this is the first tracer */
				if ((do_routed_bgutil)&&(input_port_lptr [active_queue_index]->bgutil_routed_state_ptr == OPC_NIL)
					&&(pkptr!=OPC_NIL)&&(op_pk_encap_flag_is_set(pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE))
					{
					/* this is the first tracer packet - allocate bgutil routed state */
					input_port_lptr [active_queue_index]->bgutil_routed_state_ptr = 
						oms_bgutil_routed_state_create (UNITS_IN_BPS, DO_NOT_SCALE);
					}

				/*	Call procedure to compute background 		*/
				/*	utilization delay.							*/
				bkg_delay = oms_bkg_util_delay_compute (pkt_insertion_time, 
								input_port_lptr [active_queue_index]->bkg_util_q_info_ptr, 
								my_bgutil_info_ptr, tx_delay, my_lanhandle->lan_speed,
								pkptr, input_port_lptr [active_queue_index]->bgutil_routed_state_ptr, -1.0, 0.0, 0.0);
				}

			/* Total service time includes interfarme gap,		*/
			/* background utilization and transmisssion delay.	*/
			/* The interframe gap delay for the FDDI and TR		*/
			/* LANs is equal to the station latency time.		*/
			service_time = tx_delay + bkg_delay + interframe_gap;

			/*	Mark the server busy.	*/
			input_port_server_status [active_queue_index] = EthC_Lan_Busy;

			break;
			}

		case EthC_Sw_Lan_Sw_Proc_Q:
			{
			/*	This is sw proc queue.						*/
			/*	Process the packet from the queue.			*/	
			pkptr = (Packet* ) op_prg_list_access (sw_proc_lptr [active_queue_index]->queue, OPC_LISTPOS_HEAD);

			/*	This is switched LAN. Compute delay based on */
			/*	switching speed. Switching delay is in pkts/sec.*/
			sw_processing_delay = 1.0 / switching_speed;

			/*	Retrive packet insertion time from the packet.*/
			pkt_insertion_time = op_pk_stamp_time_get (pkptr);
			
			/* Allocate the bgutil routed state, if this is the first tracer */
			if ((do_routed_bgutil)&&(sw_proc_lptr [active_queue_index]->bgutil_routed_state_ptr == OPC_NIL)
					&&(pkptr!=OPC_NIL)&&(op_pk_encap_flag_is_set(pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE))
					{
					/* this is the first tracer packet - allocate bgutil routed state */
					sw_proc_lptr [active_queue_index]->bgutil_routed_state_ptr = 
						oms_bgutil_routed_state_create (UNITS_IN_BPS, DO_NOT_SCALE);
					}
	
			/*	Call procedure to compute background 		*/
			/*	utilization delay.							*/
			bkg_delay = oms_bkg_util_delay_compute (pkt_insertion_time, sw_proc_lptr [active_queue_index]->bkg_util_q_info_ptr, 
											my_bgutil_info_ptr, sw_processing_delay, my_lanhandle->lan_speed,
											pkptr, sw_proc_lptr [active_queue_index]->bgutil_routed_state_ptr, -1.0, 0.0, 0.0);

			/*	Compute total service time.					*/
			service_time = sw_processing_delay + bkg_delay;
					
			/*	Mark the server busy.						*/
			sw_proc_server_status [active_queue_index] = EthC_Lan_Busy;
					
			break;
			}

		case EthC_Sw_Lan_Output_Port_Q:
			{
			/*	Process the packet from the queue to be serviced	*/
			pkptr = (Packet* ) op_prg_list_access (output_port_lptr [active_queue_index]->queue, OPC_LISTPOS_HEAD);

			/*	Compute transmission delay. If the packet 	*/
			/*	is from an external member, then we don't	*/
			/*	need to calculate the input port delay as	*/
			/*	it will be computed on the outgoing link.	*/
			if (active_queue_index < external_mem_count)
				{
				/*	This packet is for an external member.	*/
				tx_delay  = 0.0;
				bkg_delay = 0.0;
				}
			else
				{
				/*	Determine the packets length (in bits) 	*/
				pk_size = (double) op_pk_total_size_get (pkptr);

				/*	The packet is for an internal member	*/
				/*	Compute the transmission delay based on	*/
				/*	the LAN operating speed.				*/
				tx_delay = llm_tx_delay_compute (my_lanhandle, pk_size);

				/*	Call procedure to retrive packet insertion	*/
				/*	time from the packet.						*/
				pkt_insertion_time = op_pk_stamp_time_get (pkptr);
				
				/* Allocate the bgutil routed state, if this is the first tracer */
				if ((do_routed_bgutil)&&(output_port_lptr [active_queue_index]->bgutil_routed_state_ptr == OPC_NIL)
					&&(pkptr!=OPC_NIL)&&(op_pk_encap_flag_is_set(pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE))
					{
					/* this is the first tracer packet - allocate bgutil routed state */
					output_port_lptr [active_queue_index]->bgutil_routed_state_ptr = 
						oms_bgutil_routed_state_create (UNITS_IN_BPS, DO_NOT_SCALE);
					}
				
	
				/*	Call procedure to compute background 		*/
				/*	utilization delay.							*/
				bkg_delay = oms_bkg_util_delay_compute (pkt_insertion_time, 
								output_port_lptr [active_queue_index]->bkg_util_q_info_ptr, 
								my_bgutil_info_ptr, tx_delay, my_lanhandle->lan_speed,
								pkptr, output_port_lptr [active_queue_index]->bgutil_routed_state_ptr, -1.0, 0.0, 0.0);
				}

			/* Compute total service time. The interframe gap	*/
			/* delay for the FDDI and TR LANs is equal to the	*/
			/* station latency time.							*/
			service_time = tx_delay + bkg_delay + interframe_gap;

			/*	Mark the server busy.	*/
			output_port_server_status [active_queue_index] = EthC_Lan_Busy;

			break;
			}

		default:
			{
			break;
			}
		}

	/*	Returns	service time.								*/
	FRET (service_time);
	}


void 
llm_mac_server_status_table_create ()
	{
	int				i;

	/**	This function is called in case of the switched LAN. 	**/
	/**	There are three server lists: Input port, Sw proc and 	**/
	/**	Output port. Allocates memory for each list that 		**/
	/**	keeps record for each server status. Intilizes each 	**/
	/**	server status entry.									**/
	FIN (llm_mac_server_status_table_create ());

	/*	Allocates memory for the array that keeps record  for 	*/
	/*	each input port, sw_prcoc and output port server.		*/
	input_port_server_status	= (int *) op_prg_mem_alloc (device_count * sizeof (int));
	sw_proc_server_status 		= (int *) op_prg_mem_alloc (device_count * sizeof (int));
	output_port_server_status 	= (int *) op_prg_mem_alloc (device_count * sizeof (int));
	
	/*	Initilaize all servers to idle.							*/
	for (i = 0;	i < device_count; i++)
		{
		input_port_server_status [i] 	= EthC_Lan_Idle;
		sw_proc_server_status [i] 		= EthC_Lan_Idle;
		output_port_server_status [i] 	= EthC_Lan_Idle;
		}

	FOUT;
	}


Boolean
llm_mac_svc_compl_handle (int queue_index_code)
	{
	Boolean			queue_empty = OPC_FALSE;

	/** This function is called when service is completed. 		**/
	FIN (llm_mac_svc_compl_handle (queue_index_code));

	switch (lan_technology)
		{
		case LlmC_Switched_Lan:
			{
			/*	This is a switched lan. Call procedure 			*/
			/*	to either send the packet to the destination	*/
			/*	if it has completed three stages of service 	*/
			/*	or insert the packet in the next service stage.	*/
			queue_empty = llm_mac_switched_svc_completion (queue_index_code);
			
			break;
			}

		default:
			{
			break;
			}
		}
	FRET (queue_empty);
	}


Boolean
llm_mac_switched_svc_completion (LlmT_Queue_Id queue_index_code)
	{
	LlmT_Queue_Id			active_queue_id;
	EthT_Sw_Lan_Q_Type		queue_type;
	Packet*					pkptr;
	Boolean					queue_empty = OPC_FALSE;
	int						outstrm;
	OpT_Int64				src_addr;
	Boolean					pkt_is_outbound = OPC_FALSE;

	/**	This function performs one of the following functions 	**/
	/**	based on the queue index code:						  	**/
	/**	 1. Remove the packet from the input port queue and 	**/
	/**		inserts in the switch processing queue. Marks the 	**/
	/**		input port queue server idle.Sets the transition 	**/
	/**		variable if sw proc queue is empty.					**/
	/**	 2. Remove the packet from the switch processing queue	**/
	/**		and inserts in the output port queue. Marks the   	**/
	/**		switch processing queue server idle. Sets the 	  	**/
	/**		transition variable if sw proc queue is empty.	  	**/
	/**	 3. Sends the packet to the destination if the	  	 	**/
	/**		packet has completed service at the output	  	 	**/
	/**	 	port. Marks this output port server idle and set 	**/
	/**		transition variable if output port queue is empty.	**/
	FIN (llm_mac_switched_svc_completion (queue_index_code));

	/*	Decode the queue code to get queue id and type.			*/
	llm_mac_queue_index_decode (queue_index_code, &queue_type, &active_queue_id);

	switch (queue_type)
		{
		case EthC_Sw_Lan_Input_Port_Q:
			{
			/*	Remove the packet from this queue.				*/
			pkptr = (Packet *)op_prg_list_remove (input_port_lptr [active_queue_id]->queue, OPC_QPOS_HEAD);

			/*	Decrement number of packets in the queue.		*/
			(input_port_lptr [active_queue_id]->q_size)--;

			/*	Mark this server idle.							*/
			input_port_server_status [active_queue_id] = EthC_Lan_Idle;

			/*	Set the transition variable if input port queue */
			/*	is empty.										*/
			if (input_port_lptr [active_queue_id]->q_size == 0)
				{
				queue_empty = OPC_TRUE;
				}
			else
				{
				queue_empty = OPC_FALSE;
				}

			if (llm_mac_trace_active)
				{
				op_prg_odb_print_major ("Packet has completed input port processing.", OPC_NIL, OPC_NIL);
				llm_mac_switched_active_q_info_print (queue_index_code);
				llm_mac_switched_input_port_list_print ();
				}

			/*	Call procedure to perform post processing of 	*/
			/*	the packet.										*/
			llm_mac_switching_stage_processing (pkptr, active_queue_id);
			
			break;
			}
		case EthC_Sw_Lan_Sw_Proc_Q:
			{
			/*	Remove the packet from this queue.				*/
			pkptr = (Packet *)op_prg_list_remove (sw_proc_lptr [active_queue_id]->queue, OPC_QPOS_HEAD);

			/*	Decrement number of packets in the queue.		*/
			(sw_proc_lptr [active_queue_id]->q_size)--;

			/*	Set the server for the given queue to 			*/
			/*	idle and check if the queue is empty.			*/
			sw_proc_server_status [active_queue_id] = EthC_Lan_Idle;

			/*	Set the transition variable if 					*/
			/*	switch processing queue is empty.				*/
			if (sw_proc_lptr [active_queue_id]->q_size == 0)
				{
				queue_empty = OPC_TRUE;
				}
			else
				{
				queue_empty = OPC_FALSE;
				}

			if (llm_mac_trace_active)
				{
				op_prg_odb_print_major ("Packet has completed switch processing.", OPC_NIL);
				llm_mac_switched_active_q_info_print (queue_index_code);
				llm_mac_switched_sw_proc_list_print ();
				}

			/*	Call procedure to perform post processing of */
			/*	the packet.									*/
			llm_mac_output_stage_processing (pkptr, active_queue_id);

			break;
			}

		case EthC_Sw_Lan_Output_Port_Q:
			{
			/*	Remove the packet from the queue.			*/
			pkptr = (Packet *)op_prg_list_remove (output_port_lptr [active_queue_id]->queue, OPC_QPOS_HEAD);

			/*	Decrement number of packets in the queue.	*/
			(output_port_lptr [active_queue_id]->q_size)--;

			if (active_queue_id < external_mem_count)
				{
				/*	Packet is destined for external member.	*/
				pkt_is_outbound = OPC_TRUE;
				outstrm = my_lanhandle->device_list_ptr [active_queue_id]->outstrm;

				/*	Determine the source of this packet.	*/
				src_addr = llm_mac_pkt_src_addr_determine (pkptr);

				/*	Update traffic flow statistics based	*/
				/*	on source of this packet.				*/
				llm_mac_traffic_stat_update (op_pk_total_size_get (pkptr), src_addr, pkt_is_outbound, pkptr);

				/*	send the packet.						*/
				op_pk_send (pkptr, outstrm);
				}
			else
				{
				/*	Packet is destined for internal member.	*/
				pkt_is_outbound = OPC_FALSE;

				/*	Determine the source of this packet.	*/
				src_addr = llm_mac_pkt_src_addr_determine (pkptr);

				/*	Update traffic flow statistics based	*/
				/*	on source of this packet.				*/
				llm_mac_traffic_stat_update (op_pk_total_size_get (pkptr), src_addr, pkt_is_outbound, pkptr);

				/*	This case requires special processing.	*/
				/*	Call procedure to send the packet		*/ 
				llm_mac_higher_layer_pkt_send (pkptr);
				}

			/*	Set the server for the given queue to 		*/
			/*	idle and check if the queue is empty.		*/
			output_port_server_status [active_queue_id] = EthC_Lan_Idle;
			if (output_port_lptr [active_queue_id]->q_size == 0)
				{
				queue_empty = OPC_TRUE;
				}
			else
				{
				queue_empty = OPC_FALSE;
				}

			/*	Prints active queue information and the 	*/
			/*	output port list under debug mode.			*/
			if (llm_mac_trace_active)
				{
				op_prg_odb_print_major ("Packet has completed output port processing.", "Sending packet.", OPC_NIL);
				llm_mac_switched_active_q_info_print (queue_index_code);
				llm_mac_switched_output_port_list_print ();
				}

			break;
			}	
		
		default:
			{
			break;
			}
		}

	FRET (queue_empty);
	}


void 
llm_mac_switching_stage_processing (Packet* lan_pkptr, LlmT_Queue_Id active_queue_id)
	{
	EthT_Dest_Type		dest_type = EthC_Addr_Unspec;
	OpT_Int64			dest_addr;
	int					mac_id;
	int					outstrm;
	Packet*				cp_pkptr;
	LlmT_Queue_Id		int_mem_q_id = INVALID_QUEUE_INDEX;
	LlmT_Queue_Id		queue_id = INVALID_QUEUE_INDEX;
	int					i;
	Boolean				dest_outstrm_found = OPC_FALSE;
	OpT_Int64			src_addr;

	/**	This function is called when the node is acting as a 		**/
	/**	switched LAN. Insert the packet in the switch processing	**/
	/** queue based	on the destination address. Schedule a self 	**/
	/**	intrpt to start service.									**/
	FIN (llm_mac_switching_stage_processing (lan_pkptr, active_queue_id));
	
	/*	Call procedure to determine the destination type: 			*/
	/*	Internal member, external member or broadcast address.		*/
	llm_mac_pkt_dest_type_find (lan_pkptr, &dest_type, &dest_addr, &mac_id);
	
	/* Do not attempt to send background packets sourced on this router to go back to a higher	*/
	/* layer even though they have broadcast destination address, but rather just send them out	*/
	if ((op_pk_encap_flag_is_set (lan_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE) && 
		(dest_addr == ETH_MAC_BROADCAST_ADDR))
		{		
		/* This is a background tracer packet. Find whether it has been created by this node.	*/
		src_addr = llm_mac_pkt_src_addr_determine (lan_pkptr);

		if (src_addr == my_address)
			{	
			/* The packet was created at this node. Send it out on all external interafces.	*/
			for (i = 0; i < external_mem_count; i++)
				{
				cp_pkptr = op_pk_copy (lan_pkptr);
										
				/*	Call procedure to schedule switch processing 	*/
				/*	completion.										*/
				llm_mac_switching_stage_pkt_arrival_handle (cp_pkptr, i);
				}
			FOUT;
			}		
		}
	
	switch (dest_type)
		{
		case EthC_Internal_Member_Addr:
			{
			/*	Packet is destined for internal member. Call 		*/
			/*	procedure to find the queue in which the packet is	*/
			/*	inserted based on the local and remote port 		*/
			/*	information inside the packet.						*/
			int_mem_q_id = llm_mac_internal_member_queue_id_get (lan_pkptr);
			
			/*	Switch processing list has external member records first*/
			queue_id = external_mem_count + int_mem_q_id;
	
			/*	Call procedure to schedule switch processing 		*/
			/*	completion.											*/
			llm_mac_switching_stage_pkt_arrival_handle (lan_pkptr, queue_id);
			
			break;
			}
		case EthC_External_Member_Addr:
			{
			/* 	This packet is either destined for external member or 	*/
			/*	remote device of the LAN, find out the out-stream id 	*/
			/*	based on the destination address.						*/
			if (llm_mac_trace_active)
				{
				printf ("	DEST ADDR = "OPC_INT64_FMT"\n", dest_addr);
				printf (" 	MIN ADDR  = "OPC_INT64_FMT"\n", min_mac_addr);
				printf (" 	MAX ADDR  = "OPC_INT64_FMT"\n", max_mac_addr);
				llm_lan_table_print ();
				llm_mac_remote_device_table_print ();
				}

			if ((dest_addr >= min_mac_addr) && (dest_addr <= max_mac_addr))
				{
				if (llm_mac_ext_mem_table_lookup (dest_addr, &outstrm) == OPC_COMPCODE_FAILURE)
					{
					if (llm_mac_trace_active)
						{
						printf ("EXT MEM TABLE LOOKUP FAILED\n");
						}
					}
				else
					{
					if (llm_mac_trace_active)
						{
						printf ("EXT MEM TABLE LOOKUP SUCCESS\n");
                   		}

					/*	Matching destination has been found as a directly	*/
					/*	connected external member.							*/
					dest_outstrm_found = OPC_TRUE;

					/*	Find the queue index in which this packet will 		*/
					/*	be inserted based on the outstrm.					*/
					queue_id = outstrm_to_ext_mem_map_ptr [outstrm];

					/*	Call procedure to schedule switch processing 		*/
					/*	completion.											*/
					llm_mac_switching_stage_pkt_arrival_handle (lan_pkptr, queue_id);
					}
				}

			/*	 a matching destination has not been found to be one of	*/
			/*	the directly connected external member, it may be:			*/
			/*		1.	A remote device -- this can be reached using one 	*/
			/*			of the broadcast capable directly connected			*/
			/*			external member.									*/
			/*		2.	It is a broadcast address -- in this case we need	*/
			/*			to send his packet to all devices, but the one		*/
			/*			from it came (handled as a separate case.)			*/
			if (dest_outstrm_found == OPC_FALSE)
				{
				/*	Check in the remote device table.						*/
				if (llm_mac_remote_device_table_lookup (dest_addr, &outstrm) == OPC_COMPCODE_SUCCESS)
					{
					if (llm_mac_trace_active)
						{
						printf ("REM DEV TABLE LOOKUP SUCCESSFUL\n");
						}

					/*	Find the queue index in which this packet will 		*/
					/*	be inserted based on the outstrm.					*/
					queue_id = outstrm_to_ext_mem_map_ptr [outstrm];

					/*	Call procedure to schedule switch processing 		*/
					/*	completion.											*/
					llm_mac_switching_stage_pkt_arrival_handle (lan_pkptr, queue_id);
					}
				else
					{
					if (llm_mac_trace_active)
						{
						printf ("REMOTE DEVICE TABLE LOOKUP FAILED .. BCASTING ...\n");
               		 	}
					
					/*	Broadcast the packet to all broadcast capable 		*/
					/*	external members of the LAN node except to the 		*/
					/*	broadcast capable member if that member has 		*/
					/*	generated the packet.								*/
					for (i = 0; i < bcast_capable_ext_mem_table_size; i++)
						{
						/*	If this packet has arrived from the broadcast 	*/
						/*	capable external member, then don't broadcast	*/
						/* 	the packet to that member.						*/
						if (my_lanhandle->device_list_ptr [active_queue_id]->instrm 
							!= bcast_capable_ext_mem_table_lptr [i].ext_mem_instrm)
							{
							cp_pkptr = op_pk_copy (lan_pkptr);
							
							/*	Find the queue index in which this packet will	*/
							/*	be inserted based on the outstrm.				*/
							queue_id = outstrm_to_ext_mem_map_ptr [bcast_capable_ext_mem_table_lptr [i].ext_mem_outstrm];

							/*	Call procedure to schedule switch processing 	*/
							/*	completion.										*/
							llm_mac_switching_stage_pkt_arrival_handle (cp_pkptr, queue_id);
							}
						}

					/*	Destroy the original packet.						*/
					op_pk_destroy (lan_pkptr);
					}
				}
			
			break;
			}

		case EthC_Broadcast_Addr:
			{
			/*	Check if the packet is ethernet broadcast packet or		*/
			/*	bribge broadcast packet.								*/
			if (dest_addr == ETH_MAC_BROADCAST_ADDR)
				{
				if (op_pk_encap_flag_is_set (lan_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE)
					{
					/* This is a multicast tracer packet.					*/
					/* Send only one copy of the packet even though there 	*/
					/* are potentially several workstations on this node.	*/
					for (i = 0; i < device_count; i++)
						{
						/*	The packet is not broadcasted to the member that*/
						/*	generated this broadcast message.				*/
						if (i != active_queue_id)
							{
							/*	Copy the packet.							*/
							cp_pkptr = op_pk_copy (lan_pkptr);
						
							/*	Call procedure to schedule switch processing*/
							/*	completion.									*/
							llm_mac_switching_stage_pkt_arrival_handle (cp_pkptr, i);
							
							break;
							}
						}					
					}
				else
					{	
					/*	The packet is a ethernet broadcast packet. Broadcast*/
					/*	to all external and internal members of this LAN  	*/
					/*	except the member that generated this message.		*/
					/*	Loop through all members to broadcast the packet.	*/ 
					for (i = 0; i < device_count; i++)
						{
						/*	The packet is not broadcasted to the member that*/
						/*	generated this broadcast message.				*/
						if (i != active_queue_id)
							{
							/*	Copy the packet.							*/
							cp_pkptr = op_pk_copy (lan_pkptr);
						
							/*	Call procedure to schedule switch processing*/
							/*	completion.									*/
							llm_mac_switching_stage_pkt_arrival_handle (cp_pkptr, i);
							}
						}
					}
				}
			else
				{
				/*	The packet is bridge broadcast packet. Broadcast	*/
				/*	to all broadcast capable members except the 		*/
				/*	member that generated this packet.					*/
				for (i = 0; i < bcast_capable_ext_mem_table_size; i++)
					{
					if (my_lanhandle->device_list_ptr [active_queue_id]->instrm 
							!= bcast_capable_ext_mem_table_lptr [i].ext_mem_instrm)
						{
						/*	Copy the packet.							*/
						cp_pkptr = op_pk_copy (lan_pkptr);
						
						/*	Call procedure to schedule switch processing*/
						/*	completion.									*/
						llm_mac_switching_stage_pkt_arrival_handle (cp_pkptr, i);
						}
					}
				}

			/*	Destroy the packet.										*/
			op_pk_destroy (lan_pkptr);

			break;
			}

		default:
			{			
			/*	Destroy the packet if it is not destined for me or for	*/
			/* any devices connected to me through LAN link.			*/
			op_pk_destroy (lan_pkptr);
			
			break;
			}
		}

	FOUT;
	}


void
llm_mac_switching_stage_pkt_arrival_handle (Packet* pkptr, LlmT_Queue_Id queue_id)
	{
	EthT_Sw_Lan_Q_Type		queue_type;
	LlmT_Queue_Id			queue_index_code = INVALID_QUEUE_INDEX;
	double					pkt_svc_time = 0;

	/**	Inserts packet in the switch processing queue 		**/
	/**	and schedules service completion if this packet is	**/
	/** at the head of the queue and the server is idle.	**/
	FIN (llm_mac_switching_stage_pkt_arrival_handle (pkptr, queue_id));

	/*	Stamp the packet to store pkt insertion time. 		*/
	/*	This time is used for calculating background 		*/
	/*	utilization delay.								*/
	op_pk_stamp (pkptr);

	/*	Insert the packet in the member switch 				*/
	/*	processing queue and increment its size.			*/
	op_prg_list_insert (sw_proc_lptr [queue_id]->queue, pkptr, OPC_LISTPOS_TAIL);
	sw_proc_lptr [queue_id]->q_size++;

	/*	Set queue type to be sw_proc as this is a 			*/
	/*	sw_proc queue.										*/
	queue_type = EthC_Sw_Lan_Sw_Proc_Q;

	/*	Obtain the queue index code based on the queue 		*/
	/*	type and queue index that contains the packet.		*/
	queue_index_code = llm_mac_queue_index_encode (queue_type, queue_id);

	/*	Check if the server is idle.						*/
	if (sw_proc_server_status [queue_id] == EthC_Lan_Idle)
		{
		/*	Obtain the packet service time.					*/
		pkt_svc_time = llm_mac_switched_pkt_svc_time_compute (queue_index_code);
			
		/*	Schedule service time for the packet.			*/
		op_intrpt_schedule_self (op_sim_time () + pkt_svc_time, queue_index_code);
		}

	if (llm_mac_trace_active)
		{
		op_prg_odb_print_major ("Packet has entered in switch processing queue.", OPC_NIL, OPC_NIL);
		llm_mac_switched_active_q_info_print (queue_index_code);
		llm_mac_switched_sw_proc_list_print ();
		}
	
	FOUT;
	}


void
llm_mac_output_stage_processing (Packet* pkptr, LlmT_Queue_Id queue_id)
	{
	EthT_Sw_Lan_Q_Type				queue_type = EthC_Sw_Lan_Output_Port_Q;
	LlmT_Queue_Id					queue_index_code = INVALID_QUEUE_INDEX;
	double							pkt_svc_time = 0;

	/**	Insert the packet in the output port queue.			**/
	/**	Schedules service completion if this packet is at 	**/
	/**	the head of the queue and server is idle.			**/
	FIN (llm_mac_output_stage_processing (pkptr, queue_id));

	/*	Stamp the packet to store pkt insertion time. 		*/
	/*	This time is used for calculating background 		*/
	/*	utilization delay.									*/
	op_pk_stamp (pkptr);

	/*	Insert the packet in the member output port			*/
	/*	processing queue and increment its size.			*/
	op_prg_list_insert (output_port_lptr [queue_id]->queue, pkptr, OPC_LISTPOS_TAIL);
	output_port_lptr [queue_id]->q_size++;

	/*	Obtain the queue index code.						*/
	queue_index_code = llm_mac_queue_index_encode (queue_type, queue_id);

	if (output_port_server_status [queue_id] == EthC_Lan_Idle)
		{
		/*	Obtain the packet service time.					*/
		pkt_svc_time = llm_mac_switched_pkt_svc_time_compute (queue_index_code);
			
		/*	Schedule service time for the packet.				*/
		op_intrpt_schedule_self (op_sim_time () + pkt_svc_time, queue_index_code);
		}
	
	if (llm_mac_trace_active)
		{
		op_prg_odb_print_major ("Packet has entered in  output port queue.", OPC_NIL, OPC_NIL);
		llm_mac_switched_active_q_info_print (queue_index_code);
		llm_mac_switched_output_port_list_print ();
		}
	
	FOUT;
	}

		
void
llm_mac_queue_index_decode (LlmT_Queue_Id queue_index_code, EthT_Sw_Lan_Q_Type* queue_type_ptr, int* active_queue_index_ptr)
	{
	/**	This function is called when the node is acting	**/
	/** as a switched LAN. Decode the passed in queue 	**/
	/**	index to obtain queue type and queue index from	**/
	/** which the packet needs to be accessed or removed**/
	FIN (llm_mac_queue_index_decode (queue_index_code, queue_type_ptr, active_queue_index_ptr));

	/*	Check the range in which passed in queue index 	*/
	/*	code lies. There are three different sets of	*/
	/*	queues in the switched LAN. 					*/
	if (queue_index_code < device_count)
		{
		/*	The queue index code is less than the device*/
		/*	count, the queue is an input port queue.	*/
		*queue_type_ptr = EthC_Sw_Lan_Input_Port_Q;
		}
	else if ((queue_index_code >= device_count) && (queue_index_code < (2 * device_count))) 
		{
		/*	This is a switch processing queue.			*/
		*queue_type_ptr = EthC_Sw_Lan_Sw_Proc_Q;
		}
	else
		{
		/*	This is an output port queue.			*/
		*queue_type_ptr = EthC_Sw_Lan_Output_Port_Q;
		}

	/*	Obtain the active queue index. 					*/
	*active_queue_index_ptr = queue_index_code % device_count;
		
	FOUT;
	}


int
llm_mac_queue_index_encode (EthT_Sw_Lan_Q_Type  queue_type, LlmT_Queue_Id active_queue_id)
	{
	LlmT_Queue_Id				q_id_code = 0;

	/**	This function returns the queue index code		**/
	/** based on the queue type and active queue index.	**/
	/**	Queue index code is based on the following:		**/
	/**		Queue Type				Index Code			**/
	/**	 Input port Queue			  0 - N				**/
	/**	 Sw Proc Queue				  N - 2N			**/
	/**	 Output Port Queue			  2N - 3N			**/
	/**	Where N is the total number of internal and 	**/
	/**	external members of this LAN.					**/
	FIN (llm_mac_queue_index_encode (queue_type, active_queue_id));

	/*	Check queue type. 								*/
	switch (queue_type)
		{
		case EthC_Sw_Lan_Input_Port_Q:
			{
			/*	This is an input port queue. 			*/
			q_id_code = active_queue_id;
			break;
			}
		case EthC_Sw_Lan_Sw_Proc_Q:
			{
			/*	This is an switch processing queue.		*/
			q_id_code = active_queue_id + device_count;
			break;
			}
		case EthC_Sw_Lan_Output_Port_Q:
			{
			/*	This is an output port queue. 			*/
			q_id_code = active_queue_id + 2 * device_count;
			break;
			}
		default:
			{
			break;
			}
		}

	FRET (q_id_code);
	}


void
llm_mac_outstrm_to_ext_mem_map ()
	{
	int				outstrm_count;
	int				max_strm_index;
	int				i;

	/**	This function creates mapping between outstrm and		**/
	/**	external member id.										**/
	FIN (llm_mac_outstrm_to_ext_mem_map ());

	/*	Obtain total number of outstreams in the LAN node.		*/
	outstrm_count = op_topo_assoc_count (own_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);
	
	/*	Obtain the maximum index of any allocated output stream.*/
	max_strm_index = op_strm_max_index_out ();

	/*	Check if all the streams connected from the various		*/
	/*	receivers to this module are contiguous or not. This	*/
	/*	can be found by macthing the maximum stream index to 	*/
	/*	the stream count of the connected streams.				*/
	if (max_strm_index != (outstrm_count-1))
		{
		/*	The stream indexes connecting the receivers to	 	*/
		/*	llm_mac module are not contiguous. Generate an 		*/
		/*	error message and terminate the simulation.			*/
		op_sim_end ("Reason: The stream indexes connecting the transmitters to the",
					"        llm_mac module are not contiguous - this is a requirement",
					"        for a proper functioning of the model.","");
		} 

	/*	Allocate memory for outstrm to external member id map 	*/
	outstrm_to_ext_mem_map_ptr = (int *) op_prg_mem_alloc (outstrm_count * sizeof (int));

	/*	Loop over external members in the device list.			*/
	for (i = 0; i < external_mem_count; i++)
		{
		outstrm_to_ext_mem_map_ptr [my_lanhandle->device_list_ptr [i]->outstrm] = i;
		}

	FOUT;
	}


void
llm_mac_remote_device_table_update (OpT_Int64 src_address, int in_strm)
	{
	Boolean		remote_device_entry_exists = OPC_COMPCODE_FAILURE;
	int			i;

	/**	This function updates the remote device list if an 	**/
	/**	entry for remote device does not exist in the table.**/
	FIN (llm_mac_remote_device_table_update (src_address, in_strm));

	/*	Loop through the broadcast capable external member	*/
	/* 	table to check if the packet has arrived from the	*/
	/* 	broadcast capable external member.					*/
	for (i = 0; i < bcast_capable_ext_mem_table_size; i++)
		{
		if (bcast_capable_ext_mem_table_lptr [i].ext_mem_instrm == in_strm)
			{
			if (bcast_capable_ext_mem_table_lptr [i].ext_mem_mac_addr != src_address)
				{
				/*	Search through the remote device table for	*/
				/* 	the matching entry corresponding to the 	*/
				/*	packet's source address.					*/
				remote_device_entry_exists = llm_mac_remote_device_entry_exists (src_address);
			
				/*	If a matching entry is found, there is no	*/
				/*	need to update the table.					*/
				if (remote_device_entry_exists == OPC_COMPCODE_SUCCESS)
					{ 
					break;
					}
				else
					{
					/*	Matching entry is not found in the 		*/
					/*	table. Creates new entry in the remote 	*/
					/*	device table.Set mac address, instrm 	*/
					/*	and outstrm.							*/	
					llm_mac_remote_device_entry_create (src_address, in_strm, bcast_capable_ext_mem_table_lptr [i].ext_mem_outstrm);
					}
				}
			}
		}

	FOUT;
	}


Boolean
llm_mac_remote_device_entry_exists (OpT_Int64 src_address)
	{
	int							i;
	Boolean						status = OPC_COMPCODE_FAILURE;
	LlmT_Remote_Device_Info*	remote_device_entry_ptr;

	/**	Returns success if matching entry for the passed	**/
	/** in value of remote device address is found in the 	**/
	/**	remote device table. Otherwise returns failure.		**/
	FIN (llm_mac_remote_device_entry_exists (src_address));

	/*	Search through the remote device table to find 		*/
	/*	the matching entry.									*/
	for (i = 0; i < remote_device_table_size; i++)
		{
		remote_device_entry_ptr = (LlmT_Remote_Device_Info *) op_prg_list_access (remote_device_table_lptr, i);
		
		if (remote_device_entry_ptr->remote_device_mac_addr == src_address)
			{
			/*	Matching entry is found. Set the status 	*/
			/*	to success.									*/
			status = OPC_COMPCODE_SUCCESS;

			if (llm_mac_trace_active)
				{
				printf ("Packet has arrived from address ("OPC_INT64_FMT").", src_address);
				printf ("Matching entry exists in the Remote Device Table.");
				llm_mac_remote_device_table_print ();
				}

			break;
			}
		}
		
	FRET (status);
	}


void
llm_mac_remote_device_entry_create (OpT_Int64 rem_dev_mac_addr, int in_strm, int out_strm)	
	{
	LlmT_Remote_Device_Info*	remote_device_entry_ptr;
	char						msg [128];
	
	/**	Creates an entry for the remote device and update	**/
	/** the remote device table.							**/
	FIN(llm_mac_remote_device_entry_create (src_address, in_strm, out_strm));

	/*	Allocate memory for the remote device entry.		*/
	remote_device_entry_ptr = (LlmT_Remote_Device_Info *) op_prg_mem_alloc (sizeof (LlmT_Remote_Device_Info));

	/*	Set the remote device address.						*/
	remote_device_entry_ptr->remote_device_mac_addr = rem_dev_mac_addr;

	/*	Set instream and outstream that are connected to 	*/
	/*	the broadcast capable device that is connected to	*/
	/* 	remote device.										*/
	remote_device_entry_ptr->intermediate_device_instrm	= in_strm;
	remote_device_entry_ptr->intermediate_device_outstrm	= out_strm;

	/*	Insert the entry in the remote device table.		*/
	op_prg_list_insert (remote_device_table_lptr, remote_device_entry_ptr, OPC_LISTPOS_TAIL);

	/*	Increment remote device table size.					*/	
	remote_device_table_size++;

	if (llm_mac_trace_active)
		{
		sprintf (msg, "Packet has arrived from address ("OPC_INT64_FMT").", rem_dev_mac_addr);
		op_prg_odb_print_major (msg, "Matching entry does not exist in the", 
			"Remote Device Table. Creating new entry.", OPC_NIL);
		llm_mac_remote_device_table_print ();
		}
		

	FOUT;
	}


Compcode
llm_mac_remote_device_table_lookup (OpT_Int64 dest_addr, int* outstrm)
	{
	int								i;
	LlmT_Remote_Device_Info*		remote_device_entry_ptr;

	/*	Finds the outstrm index based on the 				*/
	/*	destination address.								*/
	FIN (llm_mac_remote_device_table_lookup (dest_addr, outstrm));

	for (i = 0; i < remote_device_table_size; i++)
		{
		remote_device_entry_ptr = (LlmT_Remote_Device_Info *) op_prg_list_access (remote_device_table_lptr, i);

		/*	Match the destination address with the lan 		*/
		/*	member entry mac address.						*/
		if (remote_device_entry_ptr->remote_device_mac_addr == dest_addr)
			{
			*outstrm = remote_device_entry_ptr->intermediate_device_outstrm;
			FRET (OPC_COMPCODE_SUCCESS);
			}
		}

	FRET (OPC_COMPCODE_FAILURE);
	}


void
llm_mac_switched_active_q_info_print (LlmT_Queue_Id queue_index_code)
	{
	LlmT_Queue_Id			active_queue_id = INVALID_QUEUE_INDEX;
	EthT_Sw_Lan_Q_Type		q_type;		
	
	/**	**/
	FIN (llm_mac_switched_active_q_info_print (queue_index_code));

	llm_mac_queue_index_decode (queue_index_code, &q_type, &active_queue_id);

	switch (q_type)
		{
		case EthC_Sw_Lan_Input_Port_Q:
			{
			break;
			}
		case EthC_Sw_Lan_Sw_Proc_Q:
			{
			break;
			}
		case EthC_Sw_Lan_Output_Port_Q:
			{
			break;
			}
		default:
			{
			break;
			}
		}
	
	FOUT;
	}


void 
llm_mac_switched_input_port_list_print ()
	{
	int							i;
	char						status [64];

 	/**	Prints list of active queue indexes.	**/	
	FIN (llm_mac_switched_input_port_list_print ());

	if (device_count == 0)
		FOUT;
	
	printf ("   Input Port Queue Index List \n");
	printf ("   =========================== \n\n");
	printf ("   Index   Q_Size   Server Status\n\n");
	printf ("   -----   ------   -------------  \n");
	/*	Loop through the devices present in this LAN	*/
	/*	and present information about this LAN.			*/
	for (i = 0; i < device_count; i++)
		{
		if (input_port_server_status [i] == EthC_Lan_Idle)
			strcpy (status, "Idle");
		else
			strcpy (status, "Busy");

		printf ("   %d        %d   %s \n", i, input_port_lptr [i]->q_size, status);
		}

	FOUT;
	}


void 
llm_mac_switched_sw_proc_list_print ()
	{
	int							i;
	char						status [64];

	/**	Prints information about the switch processing	**/
	/**	list.											**/
	FIN (llm_mac_switched_sw_proc_list_print ());

	if (device_count == 0)
		FOUT;

	printf ("   Sw Proc Queue Index List \n");
	printf ("   ======================== \n\n");
	printf ("   Index   Q_Size    Server_Status   \n\n");
	printf ("   -----   ------    ------------- \n");
	/*	Loop through the devices present in this LAN	*/
	/*	and present information about this LAN.			*/
	for (i = 0; i < device_count; i++)
		{
		if (sw_proc_server_status [i] == EthC_Lan_Idle)
			strcpy (status, "Idle");
		else
			strcpy (status, "Busy");
		printf ("   %d        %d      %s\n", i, sw_proc_lptr [i]->q_size, status);
		}

	FOUT;
	}


void 
llm_mac_switched_output_port_list_print ()
	{
	int					i;
	char				status [64];
	
	/**	Prints information about the output port list.	**/
	FIN (llm_mac_switched_output_port_list_print ());

	if (device_count == 0)
		FOUT;

	printf ("   Output Port Queue Index List \n");
	printf ("   ============================ \n\n");
	printf ("   Index   Q_Size  Server Status \n\n");
	printf ("   -----   ------  -------------   \n");
	/*	Loop through the devices present in this LAN	*/
	/*	and present information about this LAN.			*/
	for (i = 0; i < device_count; i++)
		{
		if (output_port_server_status [i] == EthC_Lan_Idle)
			strcpy (status, "Idle");
		else
			strcpy (status, "Busy");

		/*	Prepare a string for message display.	*/
		printf ("   %d        %d   %s  \n", i, output_port_lptr [i]->q_size, status);
		}

	FOUT
	}


void 
llm_mac_remote_device_table_print ()
	{
	int							i;
	LlmT_Remote_Device_Info*	remote_device_entry_ptr;
	
	/**	Prints information about the output port list.	**/
	FIN (llm_mac_remote_device_table_print ());

	/*	Loop through the devices present in this LAN	*/
	/*	and present information about this LAN.			*/
	if (remote_device_table_size == 0)
		{
		printf ("Remote device Table is empty.\n\n");
		FOUT;
		}

	printf ("   Remote Device Table \n");
	printf ("   =================== \n\n");
	printf ("   MAC Addr   Instrm  Outstrm \n\n");
	printf ("   --------   ------  -------   \n");
	for (i = 0; i < remote_device_table_size; i++)
		{
		remote_device_entry_ptr = (LlmT_Remote_Device_Info *) op_prg_list_access (remote_device_table_lptr, i);

		/*	Prepare a string for message display.	*/
		printf ("   "OPC_INT64_FMT"        %d       %d  \n", remote_device_entry_ptr->remote_device_mac_addr, 
			remote_device_entry_ptr->intermediate_device_instrm, 
			remote_device_entry_ptr->intermediate_device_outstrm);
		}

	FOUT
	}


void 
llm_mac_bcast_capable_ext_mem_table_print ()
	{
	int							i;
	
	/**	Prints information about the broadcast capable	**/
	/** external member list.							**/
	FIN (llm_mac_bcast_capable_ext_mem_table_print ());

	if (bcast_capable_ext_mem_table_size == 0)
		FOUT;

	/*	Loop through the devices present in this LAN	*/
	/*	and present information about this LAN.			*/
	printf ("   Bcast Capable Ext Member Device Table \n");
	printf ("   ====================================== \n\n");
	printf ("    External Member Type     Instrm    Outstrm    MAC Addr\n\n");
	printf ("   ---------------------    --------   -------    --------\n");
	for (i = 0; i < bcast_capable_ext_mem_table_size; i++)
		{
		/*	Prepare a string for message display.	*/
		printf ("   %d                  %d       %d      "OPC_INT64_FMT"\n", bcast_capable_ext_mem_table_lptr [i].ext_mem_type,
			bcast_capable_ext_mem_table_lptr [i].ext_mem_instrm,
			bcast_capable_ext_mem_table_lptr [i].ext_mem_outstrm, 
			bcast_capable_ext_mem_table_lptr [i].ext_mem_mac_addr);
		}

	FOUT
	}


void
llm_mac_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print error message and exit simulation 	**/
  	FIN (llm_mac_error (msg0, msg1, msg2))
	
	op_sim_end ("Error in LAN model (llm_mac):", msg0, msg1, msg2);

	FOUT
	}


void
llm_mac_warn (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print error message and exit simulation 	**/
  	FIN (llm_mac_warn (msg0, msg1, msg2))

	op_prg_odb_print_major ("Warning from LAN model (llm_mac)", msg0, msg1, msg2, OPC_NIL);

	FOUT
	}


EthT_Int_Mem_Id
llm_mac_internal_member_queue_id_get (Packet* lan_pkptr)
	{
	EthT_Port_Status					loc_port = EthC_Loc_Port_Unspec;
	EthT_Port_Status					rem_port = EthC_Rem_Port_Unspec;
	Packet*								llc_pkptr;
	EthT_Int_Mem_Id						int_mem_id = EthC_Int_Mem_Id_Unspec;
	LlmT_Trans_Connection_Table_Elem* 	trans_conn_info_ptr;
	Boolean								frag;	
						
	/**	This function is called when the packet has 	**/
	/**	arrived from the external member of the LAN 	**/
	/**	node. Returns internal member queue identifier	**/
	/**	in which the packet is inserted. Selection of 	**/
	/**	internal member queue id is based on the local	**/
	/** and remote port information contained 			**/
	/**	in the packet. If this information is not 		**/
	/**	available then internal member queue id is 		**/
	/**	randomly selected.								**/
	FIN (llm_mac_internal_member_queue_id_get (lan_pkptr));

	
    /* First check whether the frame has the 			*/
	/* encapsulated data packet.						*/ 
	if (op_pk_nfd_is_set (lan_pkptr, "data"))
		{
		/*	Decapsulate the packet to get data packet.	*/
		if (op_pk_nfd_get (lan_pkptr, "data", &llc_pkptr) == OPC_COMPCODE_FAILURE)
			{
			llm_mac_warn ("Unable to retrieve data packet from Ethernet/FDDI/TR frame.", OPC_NIL, OPC_NIL);
			}
		}

	/* Call procedure to get local and remote port		*/
	/* information from the ip datagram.				*/
	llm_mac_port_info_get (llc_pkptr, &loc_port, &rem_port, &frag);

	/* Store the data packet back into the frame.		*/
	if (op_pk_nfd_set (lan_pkptr, "data", llc_pkptr) == OPC_COMPCODE_FAILURE)	
		{
		llm_mac_warn ("Unable to set IP datagram in ethernet frame.", OPC_NIL, OPC_NIL);
		}

	/* Continue processing using obtained port			*/
	/* information.										*/
	if ((loc_port != EthC_Loc_Port_Unspec) && (rem_port != EthC_Rem_Port_Unspec))
		{
		/*	If remote port is specified for any 		*/
		/*	application, packet is destined for server.	*/
		if ((rem_port == Rlogin)	|| 
			(rem_port == Email)		|| 
			(rem_port == Ftp)		||
			(rem_port == Http)		||
			(rem_port >= GNAC_PORT_BASE && rem_port < 1024))
			{
			/*	The packet is destined for server. 	*/
			/*	There is only one server in the LAN	*/
			/*	node. The server id is equal to the	*/
			/* 	total number of workstations.		*/ 
			int_mem_id = (EthT_Int_Mem_Id)num_wkstn;
			}
		else
			{
			/*	Packet is destined for a client workstation.*/
			trans_conn_info_ptr = llm_trans_conn_record_get (my_lanhandle, rem_port, loc_port);
			if (trans_conn_info_ptr != OPC_NIL)
				{
				int_mem_id = (EthT_Int_Mem_Id) trans_conn_info_ptr->wkstn_id;
				}
			else
				{
				int_mem_id = (EthT_Int_Mem_Id) op_dist_uniform (internal_mem_count);
				}
			}
		}
	else
		{
		/*	This packet is not a tcp or udp segment. Obtain 	*/
		/*	randomly internal member queue index from the total	*/
		/* 	internal member queues.								*/
		int_mem_id = (EthT_Int_Mem_Id) op_dist_uniform (internal_mem_count);
		}
		 
	FRET (int_mem_id);
	}


void
llm_mac_port_info_get (Packet* llc_pkptr, EthT_Port_Status* local_port_ptr, EthT_Port_Status* remote_port_ptr, Boolean *frag_ptr)
	{
	IpT_Pkt_Socket_Info				socket_info;
	char							pk_format [256];
	
	/**	Get local and remote port information from 		**/
	/** ip datagram after decapsulting it.				**/
	FIN (llm_mac_port_info_get (llc_pkptr, local_port_ptr, remote_port_ptr));

	*remote_port_ptr = EthC_Rem_Port_Unspec;
	*local_port_ptr  = EthC_Loc_Port_Unspec;
	*frag_ptr		= OPC_FALSE;

	op_pk_format (llc_pkptr, pk_format);
	if (strcmp (pk_format, "ip_dgram_v4") == 0)
		{
		ip_support_ip_pkt_socket_info_extract (llc_pkptr, &socket_info);
		*frag_ptr = socket_info.non_initial_frag;

		if (socket_info.source_port != -1)
			*local_port_ptr = (EthT_Port_Status) socket_info.source_port;

		if (socket_info.dest_port != -1)
			*remote_port_ptr = (EthT_Port_Status) socket_info.dest_port;
		
		ip_support_ip_pkt_socket_info_contents_destroy (&socket_info);
		}

	FOUT;
	}


void
llm_mac_traffic_stat_update (OpT_Packet_Size pkt_size, OpT_Int64 pkt_src_addr, Boolean pkt_is_outbound, Packet* pkptr)
	{
	/**	Updates statistics based on the source and destination	**/
	/**	of the packet being worked on:							**/
	/**	 Arrived from?		Destined to?		Stat Update?	**/
	/**	 -------------		------------		------------	**/
	/**		Internal		 External			 Outbound		**/
	/**		Internal		 Internal			 Local			**/
	/**		External		 Internal			 Inbound		**/
	/**		External		 External			 Through		**/
	FIN (llm_mac_traffic_stat_update (pkt_size, pkt_src_add, pkt_is_outbound));

	/* Update the count for calculating mean packet sizes in llm_mac_pk_stats_update. */
	pk_size_accum_for_stat_update += pkt_size;
	pk_count_for_stat_update++;
	
	/*	Update statistics based on whether packet is outbound	*/
	/*	(i.e., destined for an external member.)				*/
	if (pkt_is_outbound == OPC_TRUE)
		{
		/*	Packet is destined for an external member. Check	*/
		/*	the source of this packet.							*/
		if (pkt_src_addr == my_address)
			{
			/*	Update outbound traffic statistics as it was	*/
			/*	generated by this LAN and destined for an 		*/
			/*	external member.								*/
			/* This will update stats for background 			*/
			/* utilization traffic if necessary.				*/
			llm_mac_pk_stats_update (pkptr, &outbound_last_stat_update_time,
				&outbound_bgutil_routed_state_ptr, 
				&outbound_pps_stathandle, &outbound_bps_stathandle);
			}                                
		else
			{
			/*	Update through/inbound traffic statistics as it */
			/*	was generated by an external node and passing	*/
			/*  through this LAN node to go to a different		*/
			/*  external member.								*/
			/* This will update stats for background 			*/
			/* utilization traffic if necessary.				*/
			llm_mac_pk_stats_update (pkptr, &through_last_stat_update_time,
				&through_bgutil_routed_state_ptr,
				&through_pps_stathandle, &through_bps_stathandle);

			llm_mac_pk_stats_update (pkptr, &inbound_last_stat_update_time,
				&inbound_bgutil_routed_state_ptr, 
				&inbound_pps_stathandle, &inbound_bps_stathandle);
			}
		}
	else
		{
		/*	Packet is destined for an internal member. Check	*/
		/*	the source of this packet.							*/
		if (pkt_src_addr == my_address)
			{
			/*	Packet was generated by this LAN. Update local	*/
			/*	traffic statistics.								*/
			/* This will update stats for background 			*/
			/* utilization traffic if necessary.				*/
			llm_mac_pk_stats_update (pkptr, &local_last_stat_update_time,
				&local_bgutil_routed_state_ptr,
				&local_pps_stathandle, &local_bps_stathandle);
			}                                
		else
			{
			/*	Packet was not generated by this LAN. Update	*/
			/*	inbound traffic statistics.						*/
			/* This will update stats for background 			*/
			/* utilization traffic if necessary.				*/
			llm_mac_pk_stats_update (pkptr, &inbound_last_stat_update_time,
				&inbound_bgutil_routed_state_ptr, 
				&inbound_pps_stathandle, &inbound_bps_stathandle);
			}
		}	

	FOUT;
	}


OpT_Int64
llm_mac_pkt_src_addr_determine (Packet* pkptr)
	{
	EthT_Frame_Fields*		pkt_field_ptr;
	OpT_Int64				source_address;

	/**	Different LAN technologies define different  packet		**/
	/**	formats -- determines the source address of the packet.	**/
	FIN (llm_mac_pkt_src_addr_determine (Packet* pkptr));

	switch (lan_mac_type)
		{
		case LlmC_10BaseT:
		case LlmC_100BaseT:
		case LlmC_1000BaseX:
			{
			/* This is an ethernet-based LAN.					*/
			op_pk_nfd_access (pkptr, "fields", &pkt_field_ptr);
			source_address = pkt_field_ptr->src_addr;
			break;
			}

		case LlmC_FDDI:
			{
			op_pk_nfd_get_int64 (pkptr, "src_addr", &source_address);
			break;
			}

		case LlmC_Token_Ring_4Mbps:
		case LlmC_Token_Ring_16Mbps:
			{
			op_pk_nfd_get_int64 (pkptr, "src_addr", &source_address);

			break;
			}

		default:
			break;
		}

	FRET (source_address);
	}


void
llm_mac_shared_frame_processing ()
	{
	int				instrm_index;
	Packet*			lan_pkptr;
	OpT_Int64		dest_addr; 
	int				protocol_type;
	LlmT_Shared_Queue_Element*	shared_llm_queue_elem_ptr;

	/*	Process the packet based on whether it arrived from the 	*/
	/*	internal or external member and insert it in the shared 	*/
	/*	lan queue.													*/
	FIN (llm_mac_shared_frame_processing ());

	/*	Obtain the stream index on which packet has arrived  	*/
	instrm_index = op_intrpt_strm ();

	/*	Obtain the arriving packet.								*/
	lan_pkptr = op_pk_get (instrm_index);
	if (lan_pkptr == OPC_NIL)
		{
		llm_mac_error ("Unable to get incoming packet in the LAN node.", OPC_NIL, OPC_NIL);
		}

	/* Allocate ememory to insert this packet in the global queue	*/
	/* representing FIFO nature of the shared LANs.					*/
	shared_llm_queue_elem_ptr = (LlmT_Shared_Queue_Element *) op_prg_mem_alloc (sizeof (LlmT_Shared_Queue_Element));
	shared_llm_queue_elem_ptr->instrm = instrm_index;

	/*  Stamp the packet. Stamp time will be used for       */
	/*  computing background utilization delay.             */
	op_pk_stamp (lan_pkptr);

	/*	Match the instrm index with the strm id of the stream	*/
	/* 	connected between "arp" module and the "LAN" module.	*/
	if (instrm_index == instrm_from_arp)
		{
		/*	Packet has arrived from internal member.	*/
		llm_mac_llc_pkt_info_obtain (lan_pkptr, &dest_addr, &protocol_type);
		shared_llm_queue_elem_ptr->pkptr = llm_mac_higher_layer_pkt_encap (lan_pkptr, dest_addr, protocol_type);
		op_prg_list_insert (shared_llm_queue_lptr, shared_llm_queue_elem_ptr, OPC_LISTPOS_TAIL);
		shared_llm_queue_size++;
		}
	else
		{
		/*	Packet has arrived from external member.	*/
		shared_llm_queue_elem_ptr->pkptr = lan_pkptr;
		op_prg_list_insert (shared_llm_queue_lptr, shared_llm_queue_elem_ptr, OPC_LISTPOS_TAIL);
		shared_llm_queue_size++;
		}

	FOUT;
	}


void
llm_mac_llc_pkt_info_obtain (Packet* llc_pkptr, OpT_Int64* dest_addr_ptr, int* protocol_type_ptr)
	{
	OpT_Packet_Size				pk_size;
	Ici*			iciptr;
	OpT_Int64		dest_addr; 
	int				protocol_type;
	char			error_string [256];

	/**	Packet has arrived from internal member. Extract 	**/
	/**	information from the associated ICI.				**/
	FIN (llm_mac_llc_pkt_info_obtain (llc_pkptr, dest_addr_ptr, protocol_type_ptr));

	/*	packet has arrived from internal member.			*/
	/*	Get the packet size..								*/
	pk_size = op_pk_total_size_get (llc_pkptr);

	/*	Process based on LAN type.	*/
	switch (lan_mac_type)
		{
		case LlmC_10BaseT:
		case LlmC_100BaseT:
		case LlmC_1000BaseX:
			{
			/*  This is an ethernet-based LAN. LLC data larger	*/
			/*	than the maximum acceptable size will cause an	*/
			/*	error and the data to be discarded.  			*/
			if (pk_size > ETH_MAX_DATA_SIZE)
				{
				/*	Generate a simulation log message when LLC data 	*/
				/*	larger than the maximum acceptable size has arrived.*/
 		      	llm_mac_incorrect_llc_pksize_log_write (pk_size);

				/* Compose and display the error message 			*/
				sprintf (error_string, "large packet with (" OPC_PACKET_SIZE_FMT ") bits", pk_size); 
				llm_mac_warn (error_string, "Discarding invalid packet.", OPC_NIL);
     	
				/* 	Destoy the packet and return from invocation. 	*/
				op_pk_destroy (llc_pkptr);
	
				FOUT;	
				}

			/* 	Obtain a handle on the ICI associated with this MAC 	*/
			/*	invocation 												*/
			iciptr = op_intrpt_ici ();
			if (iciptr == OPC_NIL)
				{
				llm_mac_error ("No ICI was received with data from higher layer", OPC_NIL, OPC_NIL);
				}

			/* 	From the ICI, obtain the intended destination address 	*/
			if (op_ici_attr_get_int64 (iciptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
				{
				llm_mac_error ("Unable to get destination address for outgoing frame.", OPC_NIL, OPC_NIL);
				}
				*dest_addr_ptr = dest_addr;

			/* 	Assign the protocol type to frame if found in ICI 		*/
			if (op_ici_attr_exists (iciptr, "protocol_type"))
				{
				if (op_ici_attr_get (iciptr, "protocol_type", &protocol_type) == OPC_COMPCODE_FAILURE)
					{
					llm_mac_error ("Unable to read protocol type from ICI.", 
						"The ICI does have a \"protocol_type\" field.",
						"Some other error must have occurred.");
					}
				*protocol_type_ptr = protocol_type;
				}	
			else
				{
				*protocol_type_ptr = -1;
				}

			break;
			}

		case LlmC_FDDI:
			{
			/* 	Obtain a handle on the ICI associated with this MAC 	*/
			/*	invocation 												*/
			iciptr = op_intrpt_ici ();
			if (iciptr == OPC_NIL)
				{
				llm_mac_error ("No ICI was received with data from higher layer", OPC_NIL, OPC_NIL);
				}

			/* Extract the destination address. */
			if (op_ici_attr_get_int64 (iciptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
				{
				llm_mac_error ("Unable to get destination address field from ICI.",
					OPC_NIL, OPC_NIL);
				}
			*dest_addr_ptr = dest_addr;

			break;
			}

		case LlmC_Token_Ring_4Mbps:
		case LlmC_Token_Ring_16Mbps:
			{
			/* 	Obtain a handle on the ICI associated with this MAC 	*/
			/*	invocation 												*/
			iciptr = op_intrpt_ici ();
			if (iciptr == OPC_NIL)
				{
				llm_mac_error ("No ICI was received with data from higher layer", OPC_NIL, OPC_NIL);
				}

			/* 	From the ICI, obtain the intended destination address 	*/
			if (op_ici_attr_get_int64 (iciptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
				{
				llm_mac_error ("Unable to get destination address for outgoing frame.", OPC_NIL, OPC_NIL);
				}
			*dest_addr_ptr = dest_addr;

			/* 	Assign the protocol type to frame if found in ICI 		*/
			if (op_ici_attr_exists (iciptr, "protocol_type"))
				{
				if (op_ici_attr_get (iciptr, "protocol_type", &protocol_type) == OPC_COMPCODE_FAILURE)
					{
					llm_mac_error ("Unable to read protocol type from ICI.", 
						"The ICI does have a \"protocol_type\" field.",
						"Some other error must have occurred.");
					}
				*protocol_type_ptr = protocol_type;
				}	
			else
				{
				*protocol_type_ptr = -1;
				}

			break;
			}

		default:
			{
			break;
			}
		}
	FOUT;
	}


Packet*
llm_mac_higher_layer_pkt_encap (Packet*	llc_pkptr, OpT_Int64 dest_addr, int protocol_type)
	{
	Packet*					pkptr;
	EthT_Frame_Fields*		packet_field_ptr;

	/**	Create a MAC layer frame and encapsulate the packet that 	**/
	/**	arrived from the higher layer. Set fields like destination 	**/
	/**	address, source address protocol in the packet. Insert in 	**/
	/**	the queue based on the passed value of the queue id.		**/
	FIN (llm_mac_higher_layer_pkt_encap (llc_pkptr, dest_addr, protocol_type));

	/*	Process based on LAN type.								*/
	switch (lan_mac_type)
		{
		case LlmC_10BaseT:
		case LlmC_100BaseT:
		case LlmC_1000BaseX:
			{
			/* 	Create an Ethernet frame in which to encapsulate the 	*/
			/*	LLC data.												*/
			pkptr = op_pk_create_fmt ("ethernet_v2");
			if (pkptr == OPC_NIL)
				{
				llm_mac_error ("Unable to create Ethernet frame for encapsulation.", OPC_NIL, OPC_NIL);
				}
	
			if (op_pk_nfd_set (pkptr, "data", llc_pkptr) == OPC_COMPCODE_FAILURE)
				llm_mac_error ("Unable to insert LLC data into outgoing frame.", OPC_NIL, OPC_NIL);

			/*	Destination address, source address and protocol type 	*/
			/*	are members of "fields" data structure in the ethernet	*/
			/* 	frame.	Create packet field data structure.				*/
			packet_field_ptr = ethernet_mac_pk_fdstruct_create ();
	
			/*	Assign vales to the packet field structure.				*/
			packet_field_ptr->dst_addr 			= dest_addr;
			packet_field_ptr->src_addr 			= my_address;
			packet_field_ptr->type 				= protocol_type;
			packet_field_ptr->last_sent_mac_id	= own_id;
	
			/*	Set packet submit time as this is used for 			*/
			/*	computing end to end delay at the destination node.	*/
			packet_field_ptr->submit_time		= op_sim_time ();

			/* 	Set data structure in the ethernet frame. 				*/
			if (op_pk_nfd_set (pkptr, "fields", packet_field_ptr, ethernet_mac_pk_fdstruct_copy, 
				ethernet_mac_pk_fdstruct_destroy, sizeof (EthT_Frame_Fields)) == OPC_COMPCODE_FAILURE)
				{
				llm_mac_error ("Unable to set fields in outgoing frame.", OPC_NIL, OPC_NIL);
				}

			/* 	If necessary, apply padding to the arriving frame 		*/
			if (op_pk_total_size_get (pkptr) < ETH_MIN_FRAME_SIZE + ETH_PREAMBLE_SIZE)
				{
				if (op_pk_total_size_set (pkptr, ETH_MIN_FRAME_SIZE + ETH_PREAMBLE_SIZE) == OPC_COMPCODE_FAILURE)
					{
					llm_mac_error ("Unable to set total size of outgoing frame", OPC_NIL, OPC_NIL);
					}	
				}

			break;
			}

		case LlmC_FDDI:
			{
			pkptr = op_pk_create_fmt ("fddi_mac_fr");

			if (pkptr == OPC_NIL)
				{
				llm_mac_error ("Unable to create FDDI frame for encapsulation.", OPC_NIL, OPC_NIL);
				}

			/*	LLM supports asynchronous traffic, with zero	*/
			/*	priority and non restricted token class.		*/
			/*	Set the fields in the packet.					*/
			if ((op_pk_nfd_set (pkptr, "svc_class", 0)				== OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "dest_addr", dest_addr)		== OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "src_addr", my_address)		== OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "data", llc_pkptr)			== OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "last_sent_MAC_ID", own_id)	== OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "tk_class",0)				== OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "pri", 0)					== OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "fc", 0)						== OPC_COMPCODE_FAILURE))
				{
				llm_mac_error ("Unable to set fields in FDDI MAC frame.", OPC_NIL, OPC_NIL);
				}

			break;
			}

		case LlmC_Token_Ring_4Mbps:
		case LlmC_Token_Ring_16Mbps:
			{
			/* Create a MAC frame to be used to carry the	*/
			/* LLC layer data through the TR network.		*/
			pkptr = op_pk_create_fmt ("tr_mac_fr");
			if (pkptr == OPC_NIL)
				{
				llm_mac_error ("Unable to create Token Ring frame for encapsulation.", OPC_NIL, OPC_NIL);
				}

			/*	Set the destination related fields in packet.	*/
			if ((op_pk_nfd_set (pkptr, "dest_addr", dest_addr)  == OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "src_addr",  my_address) == OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "data",		llc_pkptr)  == OPC_COMPCODE_FAILURE) ||
				(op_pk_nfd_set (pkptr, "priority",  0)          == OPC_COMPCODE_FAILURE))
				{
				llm_mac_error ("Unable to set fields in token ring MAC frame.", OPC_NIL, OPC_NIL);
				}

			/* Set the ID of the MAC in the packet field */
			op_pk_nfd_set (pkptr, "last_sent_MAC_ID", own_id);

			break;
			}

		default:
			{
			break;
			}
		}	

	/*	Stamp the packet. Stamp time will be used for 		*/
	/*	computing background utilization delay.				*/
	op_pk_stamp (pkptr);

	FRET (pkptr);
	}


double
llm_mac_shared_pkt_svc_time_compute ()
	{
	Packet*						pkptr;
	double						current_time;
	double						rcvd_pk_size;
	double						contention_delay = 0.0;
	double						last_bin_bps_load = 0.0;
	double						static_bgutil_load = 0.0;
	double						routed_bgutil = 0.0;
	double						routed_bgutil_load = 0.0;
	double						curr_bgutil_load = 0.0;
	double 						routed_packets_per_sec = 0.0;
	double						routed_pk_size_std_dev = 0.0;
	double						tx_delay;
	double						queuing_delay = 0.0;
	double						pkt_insertion_time;
	double						cont_delay_stddev = 0.0;
	double						extra_wait = 0.0;
	double						packet_service_time = 0.0;
	LlmT_Shared_Queue_Element*	shared_llm_queue_elem_ptr;
	OmsT_Bgutil_Traf_Config_Info*   traf_config_info_ptr; 
	
	/**	This function computes service completion time for 	**/
	/**	packet in case of the shared LAN.					**/
	FIN (llm_mac_shared_pkt_svc_time_compute ());

	/*	Process the packet from the queue to be serviced.	*/	
	shared_llm_queue_elem_ptr = (LlmT_Shared_Queue_Element *) 
			op_prg_list_access (shared_llm_queue_lptr, OPC_LISTPOS_HEAD);
	pkptr = shared_llm_queue_elem_ptr->pkptr;
	
	/* If this is the first tracer packet, allocate the bgutil routed state */
	if ((do_routed_bgutil)&&(shared_bgutil_routed_state_ptr == OPC_NIL)&&(pkptr!=OPC_NIL)&&
		(op_pk_encap_flag_is_set(pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE))
		{
		/* Allocate the state information we will use to track the	*/
		/* amount of routed background utilization traffic.			*/
		/* Table to compute delays experienced by outgoing flows	*/
		/* while accessing the media operating @ lan speed.			*/
		traf_config_info_ptr = oms_bgutil_config_info_retrieve();
		if (traf_config_info_ptr->do_scaling)
	   		{
		   	shared_bgutil_routed_state_ptr = 
		   		oms_bgutil_routed_state_create (UNITS_IN_BPS, DO_SCALE);
		   	}
		 else
		   	{
		   	shared_bgutil_routed_state_ptr = 
		   		oms_bgutil_routed_state_create (UNITS_IN_BPS, DO_NOT_SCALE);
		   	}
		 }

	/*	Cache the current simulation time.	*/
	current_time = op_sim_time ();

	/*	Obtain the size of the packet to update statistics.	*/
	rcvd_pk_size = (double) op_pk_total_size_get (pkptr);

	/*	Check the mode of computing contention delay as specified by the user.	*/
	if (media_cont_delay == LlmC_Cont_Delay_Load_Based)
		{
		/*	Obtain the load for the most recent statistics collection bin.	*/
		llm_mac_previous_bin_stats_get (rcvd_pk_size, &last_bin_bps_load, &last_bin_avg_pksize);

		/*	Obtain the current load due to the background utilization statically 	*/
		/*  specified via the background utilization attribute.						*/
		static_bgutil_load = oms_bkg_util_current_util_get (current_time,
			my_bgutil_info_ptr, OPC_NIL) * my_lanhandle->lan_speed;

		/* Determine the current routed background traffic util. 						*/
		/* This packet might contain a background utilization tracer packet.			*/
		/* Obtain the background utilization till the current time.						*/
		/* The value returned denotes the background utilization which is valid until 	*/
		/* right before the current time.  												*/
		if ((do_routed_bgutil) && (shared_bgutil_routed_state_ptr != OPC_NIL))
			{
			routed_bgutil = oms_bgutil_routed_utilization_get (shared_bgutil_routed_state_ptr, 
				pkptr, current_time, my_lanhandle->lan_speed, &routed_packets_per_sec, 
				&routed_pk_size_std_dev, OmsC_Bgutil_Get_Prev);
			}
		
		routed_bgutil_load = routed_bgutil * my_lanhandle->lan_speed;
		
		/* Add together the statically specified util and the routed utilization. */	
		curr_bgutil_load = static_bgutil_load + routed_bgutil_load;

		/* Update the current total load on this LAN.	*/
		total_lan_load = curr_bgutil_load + last_bin_bps_load;

		/*	Compute the contention delay based on number of stations 	*/
		/*	contending for the media and the load (instantaneous load	*/
		/*	plus the background utilization load).						*/
		contention_delay = llm_cont_delay_compute_using_table (total_lan_load, &cont_delay_stddev);

		/*	Apply correction factors to the computed contention delay	*/
		/*	(this is required because the performance tables used for	*/
		/*	the delay computation are using a fixed packet size.		*/
		contention_delay = contention_delay * llm_mac_cont_delay_adjustment_factor_get (last_bin_avg_pksize);
		}
	else
		{
		/* Determine the contention delay based on loaded distribution.	*/
		contention_delay = llm_mac_cont_delay_compute (&cont_delay_stddev);
		}

	/* Compute the queuing delay due to background traffic.	*/
	tx_delay = llm_tx_delay_compute (my_lanhandle, rcvd_pk_size);
	pkt_insertion_time = op_pk_stamp_time_get (pkptr);
	queuing_delay = oms_bkg_util_delay_compute (pkt_insertion_time, bkg_util_shared_q_info_ptr,
			my_bgutil_info_ptr, contention_delay + tx_delay, my_lanhandle->lan_speed,
			pkptr, shared_bgutil_routed_state_ptr, contention_delay, cont_delay_stddev, tx_delay);

	/* Check if the shared LAN media has completely serviced the previous	*/
	/* packet. This is indicated by the "previous_packet_service_cmpl_time"	*/
	/* (a state variable which accountd for the time till which the shared	*/
	/* media is busy servicing the current packet.)							*/
	if (current_time < previous_packet_service_cmpl_time)
		{
		/* The media has still not completely serviced the previous packet.	*/
		/* The current packet needs to wait to begin its service until the	*/
		/* previous one completely finishes. Determine the extra waiting	*/
		/* that this packet needs to do to even begin getting served. This	*/
		/* is the difference between the current time and the time when 	*/
		/* this LAN completes service activities for the previous packet.	*/
		/* Note that the LAN remains busy atleast one packet transmission	*/
		/* time and one interframe gap before servicing the next packet.	*/
		extra_wait = previous_packet_service_cmpl_time - current_time;

		/* Compute the total delay incurred by this packet. This is	*/
		/* different than the time for which the LAN remains busy	*/
		/* as it does not include the packet transmission time and	*/
		/* interframe gap.											*/
		packet_service_time = queuing_delay + contention_delay + extra_wait;
		}
	else
		{
		/* Compute the total delay incurred by this packet. This is	*/
		/* different than the time for which the LAN remains busy	*/
		/* as it does not include the packet transmission time and	*/
		/* interframe gap.											*/
		packet_service_time = queuing_delay + contention_delay;
		}

	/* Compute the new time till which the LAN will remain busy	*/
	/* servicing the current packet. This is the old busy time	*/
	/* plus the time to service the current packet.				*/
	previous_packet_service_cmpl_time = current_time + packet_service_time + tx_delay;

	/* Return the total delay incurred by this packet.	*/
	FRET (packet_service_time);
	}


void
llm_mac_previous_bin_stats_get (double rcvd_pk_size, double* previous_bin_load_ptr, 
	double* previous_bin_pksize_ptr)
	{
	double				current_time = 0.0;
	double				old_bin_end_time = 0.0;
	static double		last_bin_bps_load = 0.0;
	static double		last_bin_pkcount = 0.0;
	double				elapsed_time_since_last_win_update = 0.0;

	/**	Obtain the load for the most recent statistics collection bin.	**/
	FIN (llm_mac_previous_bin_stats_get (rcvd_pk_size, previous_bin_load_ptr, previous_bin_pksize_ptr));

	/*	Record the total bits/sec load for this LAN.	*/
	current_time = op_sim_time ();
	if (current_time > 0.0)
		{
		/*	Record windowed statistics. Check if we are in the	*/
		/*	same bin (i.e., statistic collection window.)		*/
		elapsed_time_since_last_win_update = current_time - last_bin_end_time;
		if (elapsed_time_since_last_win_update < bin_size)
			{
			/*	We are still in the same statistic collection bin. 	*/
			/*	Upadte the number of bits received in this bin.		*/
			this_bin_bit_load += rcvd_pk_size;
			this_bin_pksize_total += rcvd_pk_size;
			this_bin_pkcount++;
			}
		else
			{
			/*	Determine which was the last bin.	*/
			old_bin_end_time = last_bin_end_time;

			/*	We are in a new statistic collection window. Find	*/
			/*	the previous bin end time.							*/
			last_bin_end_time = ((floor (current_time / bin_size)) * (bin_size));

			/*	Record the previous bin's bits/sec load -- this	*/
			/*	is used to lookup the contention delays when	*/
			/*	using the "load based" mode.					*/
			last_bin_bps_load = this_bin_bit_load / bin_size;
			last_bin_avg_pksize = this_bin_pksize_total / last_bin_pkcount;

			/*	Update the windowed statistic for all the previous	*/
			/*	statistical bins before the last one.				*/
			while (old_bin_end_time + bin_size <= (last_bin_end_time))
				{
				/*	Update statistic for this statistic window.		*/
				op_stat_write_t (windowed_load_bps_stathandle, (double) this_bin_bit_load / bin_size, old_bin_end_time);

				/*	Record the last bin bits/sec load -- this value	*/
				/*	is used to lookup the contention delays when	*/
				/*	using the "table lookup" mode.					*/
				last_bin_bps_load = (double) this_bin_bit_load / bin_size;

				if (this_bin_pkcount == 0.0)
					{
					last_bin_avg_pksize = 0.0;
					last_bin_pkcount = 0.0;
					}
				else
					{
					last_bin_avg_pksize = (double) this_bin_pksize_total / this_bin_pkcount;
					last_bin_pkcount = 0.0;
					}

				/*	Reset the bit load for the newer bins.			*/
				this_bin_bit_load = 0.0;
				this_bin_pksize_total = 0.0;
				this_bin_pkcount = 0.0;

				/*	Move to the next bin.							*/
				old_bin_end_time += bin_size;
				}

			/*	Set the number of received in this bin.				*/
			this_bin_bit_load = rcvd_pk_size;
			this_bin_pksize_total = rcvd_pk_size;
			this_bin_pkcount = 1.0;
			}
		}

	/* Set the appropriate return values.	*/
	*previous_bin_load_ptr = last_bin_bps_load;
	if (this_bin_pkcount == 0.0)
		{
		*previous_bin_pksize_ptr = rcvd_pk_size;
		}
	else
		{
		*previous_bin_pksize_ptr = this_bin_pksize_total / this_bin_pkcount;
		}
	
	FOUT;
	}


double
llm_cont_delay_compute_using_table (double specified_load, double* cont_del_stddev_ptr)
	{
	int				lower_index, higher_index;
	double			contention_delay = 0.0;
	double			lower_cont_delay, higher_cont_delay;
	double			lower_load, higher_load;

	/**	Computes contention delay based on table lookup for the	**/
	/**	specified load.											**/
	FIN (llm_cont_delay_compute_using_table (specified_load, cont_del_stddev_ptr));

	/* If the specified load is zero, then the service for this	*/
	/* packet is assumed to be started immediately.				*/
	if (specified_load == 0.0)
		{
		contention_delay = 0.0;
		*cont_del_stddev_ptr = 0.0;
		}

	else if (specified_load >= my_lanhandle->lan_speed)
		{
		/* The specified load exceeds the LAN's operating speed.	*/
		/* In this case, we will cap the value for the contention	*/
		/* delay of the maximum load value available for this LAN.	*/
		contention_delay = op_dist_outcome (shared_llm_perf_table_ptr [lan_perf_table_max_index].service_time_distptr);
		*cont_del_stddev_ptr = sqrt (shared_llm_perf_table_ptr [lan_perf_table_max_index].service_time_variance);
		}

	else
		{
		/* Determine the index range between which the	*/
		/* specified load resides.						*/
		lower_index = (int) (floor (specified_load / shared_mode_load_gran));
		higher_index = (int) (ceil (specified_load / shared_mode_load_gran));

		/* Check the case if the two indices happen to be the same.	*/
		if (lower_index == higher_index)
			{
			/* Determine the contention delay for this index.	*/
			contention_delay = op_dist_outcome (shared_llm_perf_table_ptr [lower_index].service_time_distptr);
			*cont_del_stddev_ptr = sqrt (shared_llm_perf_table_ptr [lower_index].service_time_variance);
			}
		else
			{
			/* Determine the loads corresponding to these indices.	*/
			lower_load = lower_index * shared_mode_load_gran;
			higher_load = higher_index * shared_mode_load_gran;

			/* Determine the contention delay for these loads.	*/
			if (lower_load == higher_load)	
				{
				contention_delay = op_dist_outcome (shared_llm_perf_table_ptr [lower_index].service_time_distptr);
				*cont_del_stddev_ptr = sqrt (shared_llm_perf_table_ptr [lower_index].service_time_variance);
				}
			else
				{
				/* If the lower load is 0.0, then the contention delay for this	*/
				/* load is also assumed to be 0.0 seconds.						*/
				if (lower_load == 0.0)
					{
					lower_cont_delay = 0.0;
					*cont_del_stddev_ptr = 0.0;
					}
				else
					{
					lower_cont_delay = op_dist_outcome (shared_llm_perf_table_ptr [lower_index].service_time_distptr);
					*cont_del_stddev_ptr = sqrt (shared_llm_perf_table_ptr [lower_index].service_time_variance);
					}

				higher_cont_delay = op_dist_outcome (shared_llm_perf_table_ptr [higher_index].service_time_distptr);

				/* Interpolate the contention delay between these two values.	*/
				contention_delay = lower_cont_delay + 
					(((higher_cont_delay - lower_cont_delay) / (higher_load - lower_load)) *
					 ((higher_load - specified_load) / (specified_load - lower_load)));
				}
			}
		}

	FRET (contention_delay);
	}


double	
llm_mac_cont_delay_compute (double* cont_del_stddev_ptr)
	{
	double		contention_delay = 0.0;

	/**	Computes contention delay based on the delay and distribution	**/
	/**	provided for the "contention_delay" model attribute, if they	**/
	/** are different than "Load Based."								**/
	FIN (llm_mac_cont_delay_compute ());

	/* Based on the loaded distribution, obtain a contention delay.	*/
	contention_delay 	 = oms_dist_outcome (contention_delay_dhandle);
	*cont_del_stddev_ptr = oms_dist_variance_compute (contention_delay_dhandle);

	FRET (contention_delay);
	}


Boolean 
llm_mac_shared_svc_completion ()
	{
	Packet*				pkptr;
	Boolean				discard_packet = OPC_FALSE;
	Packet*				cp_pkptr;
	Packet*				llc_pkptr;
	int					i, outstrm;
	double				pksize, tx_delay, delay;
	Boolean				queue_empty = OPC_FALSE;
	double				creation_time = 0.0;
	Boolean				data_found = OPC_FALSE;
	double				ete_delay = 0.0;
	OpT_Int64			src_addr = -1;
	OpT_Int64			dest_addr = -1;
	EthT_Dest_Type		dest_type = EthC_Addr_Unspec;
	int					last_sent_mac_id;
	Boolean				process_packet = OPC_FALSE;
	LlmT_Shared_Queue_Element*	shared_llm_queue_elem_ptr;

	/**	This function broadcasts the packet to internal and	**/
	/**	all external members. Also mark the server idle and	**/
	/**	sets the transition variable to true if the queue	**/
	/** is empty.											**/
	FIN (llm_mac_shared_svc_completion ());

	/*	Remove the packet from this queue.	*/
	shared_llm_queue_elem_ptr = (LlmT_Shared_Queue_Element *) 
			op_prg_list_remove (shared_llm_queue_lptr, OPC_LISTPOS_HEAD);
	pkptr = shared_llm_queue_elem_ptr->pkptr;

	/*	Decrement number of packets in the queue.	*/
	shared_llm_queue_size--;

	/* Obtain the packet size. */
	pksize = (double) op_pk_total_size_get (pkptr);

	/*	Check if the packet needs to be forwarded or destroyed.	*/
	/* 	(e.g., a packet may be discarded for ethernet shared	*/
	/*	media to mimic the case where a packet has had sixteen	*/
	/*	attempts to successfully transmit the packet.)			*/
	discard_packet = llm_mac_check_pkt_discard ();
	if (discard_packet == OPC_TRUE)
		{
		/*	Discard this packet.	*/
		op_pk_destroy (pkptr);

		/* Update packet discard statistics.	*/
		op_stat_write (llm_pkt_discard_stathandle, 1.0);
		op_stat_write (llm_pkt_discard_stathandle, 0.0);

		/* Now its time to start working on the next packet.	*/
		/* Since the packet got dropped, the LAN can work on	*/
		/* the next packet, if any, right away. Set the busy	*/
		/* end time to indicate this.							*/
		previous_packet_service_cmpl_time = op_sim_time ();
		}
	else
		{
		/*	Extract the source and destination address from the packet.	*/
		src_addr = llm_mac_pkt_src_addr_determine (pkptr);
		llm_mac_pkt_dest_type_find (pkptr, &dest_type, &dest_addr, &last_sent_mac_id);

		/*	Process based on where the packet came from.	*/
		if (shared_llm_queue_elem_ptr->instrm == instrm_from_arp)
			{
			/*	The packet came from a higher layer in this node.	*/
			process_packet = OPC_TRUE;
			}
		else
			{
			/*	The packet from an external member.	*/
			if (src_addr == my_address)
				{
				/*	Since this node originated the packet (unicast or	*/
				/*	broadcast), we do not forward it (as this indicates	*/
				/*	that there is a loopback port or an external member	*/
				/*	the back to this node.								*/
				process_packet = OPC_FALSE;
				}
			else
				{
				/*	This packet was originated by some other source.	*/
				process_packet = OPC_TRUE;
				}
			}

		/* Check if the packet should be destroyed or forwarded to the	*/
		/* higher layer.												*/
		if (process_packet == OPC_FALSE)
			{
			/*	Destroy the packet.		*/
			op_pk_destroy (pkptr);
			}
		else
			{
			/*  Update traffic flow statistics based    */
			/*	source of this packet.               	*/
			if ((dest_addr == my_address) || 
				((dest_addr == ETH_MAC_BROADCAST_ADDR) && (src_addr != my_address)))
				{
				/*	Traffic is destined for the LAN node.	*/
				llm_mac_traffic_stat_update (pksize, src_addr, OPC_FALSE, pkptr);
				}
			else
				{
				/*	Traffic is destined for an external node.	*/
				llm_mac_traffic_stat_update (pksize, src_addr, OPC_TRUE, pkptr);
				}
			
			/*	Broadcast the packet to all external and internal members (in	*/
			/*	the shared LAN mode, there is only one internal member.) First	*/
			/*	take care of the externally connected devices.					*/
			for (i = 0; i < external_mem_count; i++)
				{
				/*	Copy the packet.	*/
				cp_pkptr = op_pk_copy (pkptr);
				
				/*	Get the outstream from the external device table in the lan handle.	*/
				outstrm = my_lanhandle->device_list_ptr [i]->outstrm;

				/*	Send the packet.	*/
				op_pk_send (cp_pkptr, outstrm);
				}

			/*	If the packet is destined for this node, it must be forwarded	*/
			/*	to the higher layer. Otherwise, discard it.						*/
			/*  The second condition describes multicast tracer packets sourced	*/
			/*  on node other than this node. These packets will have a 		*/
			/*  broadcast destination address.									*/
			if ((dest_addr == my_address)				
				|| ((dest_addr == ETH_MAC_BROADCAST_ADDR) && (src_addr != my_address)))
				{
				/*	The packet must be forwarded to the higher layer in this	*/
				/*	node. Compute transmission delay before sending if the 		*/
				/*	packet is generated by internal member. Otherwise if the 	*/
				/*	packet has arrived from external member then the 			*/
				/*	transmission delay is calculated on the link.				*/
				if (src_addr == my_address)
					{
					tx_delay = pksize / my_lanhandle->lan_speed;
					}
				else
					{
					tx_delay = 0.0;
					}

				/*	Decapsulate the higher layer packet before sending it.		*/
				llc_pkptr = llm_mac_higher_layer_pkt_decap (pkptr, &data_found, &creation_time);

				/*	If there is any higher layer data, then send it to the	*/
				/*	higher layer after including packet transmission delay.	*/
				if (data_found == OPC_TRUE)
					{
					/*	Record ETE delay.	*/
					delay = op_sim_time () + tx_delay;
					ete_delay = (delay - creation_time);
					op_stat_write (ete_delay_stathandle, ete_delay);

					/*	Send the packet.	*/
					op_pk_send_delayed (llc_pkptr, outstrm_to_arp, tx_delay);
					}
				}
			else
				{
				/*	Destroy the packet.		*/
				op_pk_destroy (pkptr);
				}
			}
		}

	/*	Indicate that the LAN is no longer servicing any packet.	*/
	llm_mac_busy = EthC_Lan_Idle;

	/* Check if there are more packets waiting to be transmitted.	*/
	if (shared_llm_queue_size == 0)
		{
		/*	Indicate that the shared LAN queue is empty.	*/
		queue_empty = OPC_TRUE;
		}
	else
		{
		/*	There still are some packets waiting for transmission.	*/
		queue_empty = OPC_FALSE;
		}

	/* Remove the memory allocated to the shared queued element.	*/
	op_prg_mem_free (shared_llm_queue_elem_ptr);

	FRET (queue_empty);
	}


static Boolean
llm_mac_check_pkt_discard ()
	{
	Boolean		discard_packet = OPC_FALSE;
	double		test_outcome;
	double		computed_packet_loss_ratio;

	/**	Check if the packet needs to be forwarded or destroyed.	**/
	/** (e.g., a packet may be discarded for ethernet shared	**/
	/**	media to mimic the case where a packet has had sixteen	**/
	/**	attempts to successfully transmit the packet.)			**/
	FIN (llm_mac_check_pkt_discard ());

	/*	Check the mode in which packet drop are simulated.	*/
	if (packet_loss_ratio == LlmC_Load_Based_Packet_Loss)
		{
		/*	Determine the packet loss ratio for the current load.	*/
		computed_packet_loss_ratio = llm_plr_compute_using_table (total_lan_load);

		/* Adjust the packet loss ratio, if need be. Adjustments	*/
		/* may be required as the performance tables built using	*/
		/* a fixed packet length may yield different results for	*/
		/* different packet sizes.									*/
		computed_packet_loss_ratio *= llm_mac_packet_loss_adjustment_factor_get (last_bin_avg_pksize);
		}
	else
		{
		computed_packet_loss_ratio = packet_loss_ratio;
		}

	/*	Generate a random number between 0 and 1.	*/
	test_outcome = op_dist_uniform (1.0);

	/* Check if the packet should be discarded.	*/
	if (test_outcome < computed_packet_loss_ratio)
		{
		discard_packet = OPC_TRUE;
		}
	else
		{
		discard_packet = OPC_FALSE;
		}

	FRET (discard_packet);
	}


double
llm_plr_compute_using_table (double specified_load)
	{
	double			pkt_loss_ratio = 0.0;
	int				lower_index, higher_index;
	double			lower_plr, higher_plr;
	double			lower_load, higher_load;

	/**	Computes packet loss ratio based on table lookup for the	**/
	/**	specified load.												**/
	FIN (llm_plr_compute_using_table (specified_load));

	if (specified_load == 0.0)
		{
		pkt_loss_ratio = 0.0;
		}
	else if (specified_load >= my_lanhandle->lan_speed)
		{
		/* The specified load exceeds the LAN's operating speed.	*/
		/* In this case, we will cap the value for the packet loss	*/
		/* ratio of the maximum load value available for this LAN.	*/
		pkt_loss_ratio = shared_llm_perf_table_ptr [lan_perf_table_max_index].pkt_loss_ratio;
		}
	else
		{
		/* Determine the index range between which the	*/
		/* specified load resides.						*/
		lower_index = (int) (floor (specified_load / shared_mode_load_gran));
		higher_index = (int) (ceil (specified_load / shared_mode_load_gran));

		/* Check the case if the two indices happen to be the same.	*/
		if (lower_index == higher_index)
			{
			/* Determine the packet loss ratio for this index.	*/
			pkt_loss_ratio = shared_llm_perf_table_ptr [lower_index].pkt_loss_ratio;
			}
		else
			{
			/* Determine the load corresponding to these indices.	*/
			lower_load = lower_index * shared_mode_load_gran;
			higher_load = higher_index * shared_mode_load_gran;

			/* Determine the contention delay for these loads.	*/
			lower_plr = shared_llm_perf_table_ptr [lower_index].pkt_loss_ratio;
			higher_plr = shared_llm_perf_table_ptr [higher_index].pkt_loss_ratio;

			/* Interpolate the contention delay between these two values.	*/
			pkt_loss_ratio = lower_plr + 
				(((higher_plr - lower_plr) / (higher_load - lower_load)) *
				 ((higher_load - specified_load) / (specified_load - lower_load)));
			}
		}

	FRET (pkt_loss_ratio);
	}


Packet*
llm_mac_higher_layer_pkt_decap (Packet* lan_pkptr, Boolean* data_found_ptr, double* creation_time_ptr)
	{
	Packet*					llc_pkptr;
	EthT_Frame_Fields*		pk_fd_ptr;

	/**	Incoming packet is decapsulted and ICI is installed. 	**/
	FIN (llm_mac_higher_layer_pkt_decap (lan_pkptr, data_found_ptr, creation_time_ptr));

	/*	Process based on type of the LAN being modeled.			*/
	switch (lan_mac_type)
        {
        case LlmC_10BaseT:
        case LlmC_100BaseT:
        case LlmC_1000BaseX:
            {
            /* This is an ethernet-based LAN. Obtain the		*/
			/*	Decapsulte ethernet frame to get data packet.	*/
			if (op_pk_nfd_is_set (lan_pkptr, "data") == OPC_TRUE)
				{
				*data_found_ptr = OPC_TRUE;
				op_pk_nfd_get (lan_pkptr, "data", &llc_pkptr);
   			 	if (llc_pkptr == OPC_NIL)
					llm_mac_error("Received frame with NIL data field.",OPC_NIL,OPC_NIL);
	
				/*	Obtain destination address, source address	*/
				/*	and protocol type from the packet so that 	*/
				/*	these values are set in the ici.			*/
				if (op_pk_nfd_get (lan_pkptr, "fields", &pk_fd_ptr) == OPC_COMPCODE_FAILURE)
					{
					llm_mac_error ("Unable to obtain fields from incoming frame.", OPC_NIL, OPC_NIL);
					}

				/*	Obtain packet field information to be sent	*/
				/*	to the higher layer.						*/
				*creation_time_ptr = pk_fd_ptr->submit_time;
				}

			/* The data is not set in this packet. Set the data	*/
			/* found pointer to False and destroy the packet. 	*/
			else
				{
				*data_found_ptr = OPC_FALSE;
				}

			/*	Deallocate memory for the field data structure.	*/
			ethernet_mac_pk_fdstruct_destroy (pk_fd_ptr);

            break;
            }
 
        case LlmC_FDDI:
        case LlmC_Token_Ring_4Mbps:
        case LlmC_Token_Ring_16Mbps:
            {
            /*  This is an token ring or FDDI based LAN. Obtain		*/
			/* destination address information from the packet.		*/
			if (op_pk_nfd_is_set (lan_pkptr, "data") == OPC_TRUE)
				{
				*data_found_ptr = OPC_TRUE;
				op_pk_nfd_get (lan_pkptr, "data", &llc_pkptr);
   			 	if (llc_pkptr == OPC_NIL)
					llm_mac_error("Received frame with NIL data field.",OPC_NIL,OPC_NIL);

				/*	Obtain packet field information to be sent	*/
				/*	to the higher layer.						*/
				*creation_time_ptr = op_pk_creation_time_get (lan_pkptr);
				}

			/* The data is not set in this packet. Set the data	*/
			/* found pointer to False and destroy the packet. 	*/
			else
				{
				*data_found_ptr = OPC_FALSE;
				}

            break;
            }
 
        default:
            {
            /*  Unknown LAN type.									*/
			*data_found_ptr = OPC_FALSE;
            break;
            }
        }

	/* If the received packet contains a data packet and if this	*/
	/* packet is a segment of a segmented packet then we need to	*/
	/* place this segment into reassembly buffer.					*/ 
	if ((*data_found_ptr == OPC_TRUE) && (op_sar_pk_is_segment (llc_pkptr) == OPC_TRUE))
		{
		/* The packet does encapsulate a Sar segment. Insert 	*/
		/* the packet in the reassembly buffer.					*/
		op_sar_rsmbuf_seg_insert (reassembly_buffer, llc_pkptr);
					
		/* Check if a complete packet is present in the 		*/
		/* reassembly buffer.									*/
		if (op_sar_rsmbuf_pk_count (reassembly_buffer) >= 1)
			{
			/* An entire packet has been found in the reassembly buffer	*/
			/* Set the data found pointer to true so that the llm_mac	*/
			/* fowards the packet to the higher layer.					*/ 
			llc_pkptr = op_sar_rsmbuf_pk_remove (reassembly_buffer);
			}
					
		/* A complete packet is not present. Set the data found	*/
		/* pointer to false since we have no packet to forward	*/
		/* higher layer.										*/ 
		else
			{
			*data_found_ptr = OPC_FALSE;
			llc_pkptr = OPC_NIL;
			}
		}

	/* Regardless of addressing match, delete the 	*/
	/* MAC frame which is no longer needed. 		*/
	op_pk_destroy (lan_pkptr); 

	FRET (llc_pkptr);
	}

static void
llm_mac_pk_stats_update (Packet* pkptr, double * last_stat_update_time_ptr,
	OmsT_Bgutil_Routed_State** bgutil_routed_state_pptr, 
	Stathandle * packet_sec_shandle_ptr, Stathandle * bit_sec_shandle_ptr)
	{

	
	/** Function to update statistics 	**/
	FIN (llm_mac_pk_stats_update (pkptr, last_stat_update_time_ptr...));
	
	if (!static_bgutil_checked)
		{
		static_bgutil_checked = OPC_TRUE;
		
		/* Check if we have any current static background utiliation. */
		if (my_bgutil_info_ptr->max_index <=0 &&
			my_bgutil_info_ptr->bkg_util_table [0].bkg_util == 0)
			static_bgutil_present = OPC_FALSE;
		else
			static_bgutil_present = OPC_TRUE;
		}
	
	/* If this is the first tracer, allocate the bgutil routed state. */
	if ((do_routed_bgutil)&&(*bgutil_routed_state_pptr == OPC_NIL)&&(pkptr!=OPC_NIL)&&
		(op_pk_encap_flag_is_set(pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE))
		{
		/* this is the first tracer packet - allocate bgutil routed state */
		*bgutil_routed_state_pptr = 
			oms_bgutil_routed_state_create (UNITS_IN_BPS, DO_NOT_SCALE);
		}
	
	/* Function to update statistics for background traffic (routed + static) */
	if ((*bgutil_routed_state_pptr != OPC_NIL) || static_bgutil_present)
		{
		oms_bgutil_stats_update (pkptr, last_stat_update_time_ptr,	
			*bgutil_routed_state_pptr, OPC_NIL, 
			packet_sec_shandle_ptr,	OPC_NIL, 
			bit_sec_shandle_ptr, OPC_NIL, my_lanhandle->lan_speed, 
			((static_bgutil_present) ? llm_mac_static_bgutil_get : OPC_NIL));
		}

	/* Maintain time at which these statistics were last updated.	*/
	/* This variable will be used as the starting time if we again	*/
	/* have to backdate the background utilization statisitcs.		*/
	*last_stat_update_time_ptr = op_sim_time ();
	
	/* pkptr is OPC_NIL when this proc is called from end_sim */	
	if (pkptr != OPC_NIL)
		{
		/* Update the statistic based on the current explicit packet.	*/
		op_stat_write (*packet_sec_shandle_ptr, 1.0);
		op_stat_write (*packet_sec_shandle_ptr, 0.0);
		op_stat_write (*bit_sec_shandle_ptr, (double) op_pk_total_size_get (pkptr));
		op_stat_write (*bit_sec_shandle_ptr, 0.0);
		}

	FOUT;
	}

static void
llm_mac_static_bgutil_get (double update_time, double routed_bps,
	double routed_pps, double *static_bps, double *static_pps, void* dummy)
	{
	double static_bkg_util;
	double mean_bkg_pk_size;	
	
	/** This is a call-back from oms_bgutil external library. This	**/
	/** is used to determine static background traffic in a given	**/
	/** time interval. 												**/
	/** It uses few state variables maintained by this process to	**/
	/** compute packet size.										**/
	FIN (llm_mac_static_bgutil_get (update_time, routed_bps, routed_pps....));
		
	/* Determine the mean packet size to use in the background utilzation stat updates.	*/
	if (pk_size_accum_for_stat_update == 0 || pk_count_for_stat_update == 0)
		{
		/* no explicit packets (including no background utilization tracer pks), so		*/
		/* we have to take a guess. 													*/
		mean_bkg_pk_size = 1000;
		}
	else if (routed_bps == 0 || routed_pps == 0)
		{
		/* no background utilization tracer pks, so use the mean pk size seen.	*/ 
		mean_bkg_pk_size = (double) pk_size_accum_for_stat_update / pk_count_for_stat_update;
		}
	else
		{
		/* We have had a background utilization tracer packets, use the pk size	*/
		/* specified for the routed backgroung utilization traffic.				*/
		mean_bkg_pk_size = routed_bps / routed_pps;
		}
		
	/* Obtain static util and divide it by 4 across various traffic combinations */
	/**	 Arrived from?		Destined to?		Stat Update?	**/
	/**	 -------------		------------		------------	**/
	/**		Internal		 External			 Outbound		**/
	/**		Internal		 Internal			 Local			**/
	/**		External		 Internal			 Inbound		**/
	/**		External		 External			 Through		**/
	static_bkg_util = oms_bkg_util_current_util_get (update_time, my_bgutil_info_ptr, OPC_NIL) / 4;
			
	*static_bps = static_bkg_util * my_lanhandle->lan_speed;
	*static_pps = *static_bps / mean_bkg_pk_size;

	FOUT;
	}

static void
llm_mac_pk_stats_update_endsim (void * dummy_state, int dummy_code)
	{
	/** This procedure is scheduled for the end of simulation for the 	**/
	/** purpose of providing a background utilization stat update if 	**/
	/** needed. 														**/
	FIN (llm_mac_pk_stats_update_endsim (dummy_state, dummy_code));

	/* This will update stats for background 			*/
	/* utilization traffic if necessary.				*/
	llm_mac_pk_stats_update (OPC_NIL, &outbound_last_stat_update_time,
		&outbound_bgutil_routed_state_ptr, 
		&outbound_pps_stathandle, &outbound_bps_stathandle);

	/* This will update stats for background 			*/
	/* utilization traffic if necessary.				*/
	llm_mac_pk_stats_update (OPC_NIL, &through_last_stat_update_time,
		&through_bgutil_routed_state_ptr, 
		&through_pps_stathandle, &through_bps_stathandle);

	/* This will update stats for background 			*/
	/* utilization traffic if necessary.				*/
	llm_mac_pk_stats_update (OPC_NIL, &local_last_stat_update_time,
		&local_bgutil_routed_state_ptr, 
		&local_pps_stathandle, &local_bps_stathandle);

	/* This will update stats for background 			*/
	/* utilization traffic if necessary.				*/
	llm_mac_pk_stats_update (OPC_NIL, &inbound_last_stat_update_time,
		&inbound_bgutil_routed_state_ptr, 
		&inbound_pps_stathandle, &inbound_bps_stathandle);

	FOUT;
	}


double
llm_mac_cont_delay_adjustment_factor_get (double input_pksize)
	{
	int			index = OPC_INT_UNDEF;
	double		adjustment_factor = 1.0;
	int			lower_index, higher_index;
	double		lower_adj_factor, higher_adj_factor;
	double		lower_pkt_size, higher_pkt_size;

	/**	Computes a correction factor to be applied to the contention	**/
	/**	delay computed from performance table data lookup. This is		**/
	/**	required because the default performance tables used for the 	**/
	/** contention delay computation has been built using a constant	**/
	/**	packet size, and it is known that system performance changes	**/
	/**	with different packet sizes.									**/
	FIN (llm_mac_cont_delay_adjustment_factor_get (input_pksize));

	/* If the surrounding node is simulating a lan type other than	*/
	/* ethernet (10T, 100T or 1000X) we do not need any performance	*/
	/* adjustments.													*/
	if ((lan_mac_type == LlmC_10BaseT) || (lan_mac_type == LlmC_100BaseT) || (lan_mac_type == LlmC_1000BaseX))
		{
		/* A table is maintained to obtain adjustment factors for packet	*/
		/* loss ratio and contention delay adjustments. These adjustments	*/
		/* are required as the performance table used to model the LAN		*/
		/* behaviour is created using a fixed packet size. This function	*/
		/* returns the index associated with the input packet size that		*/
		/* should be used to obtain the appropriate adjustments.			*/

		/* If the input packet size is less than the minimum packet size	*/
		/* for which we have performance data, use the minimum value.		*/
		if (input_pksize <= 1000.0)
			{
			index = 0;
			}

		else if (input_pksize >= 12000.0)
			{
			index = LlmC_Perf_Adj_Table_Entry_Count - 1;
			}

		else
			{
			/* Determine the index range between which the	*/
			/* specified load resides.						*/
			lower_index = (int) (floor ((input_pksize - 1000.0) / 200.0));
			higher_index = (int) (ceil ((input_pksize - 1000.0) / 200.0));

			/* Check the case if the two indices happen to be the same.	*/
			if (lower_index == higher_index)
				{
				index = lower_index;
				}
			}

		/* If we do not have valid index at this stage, it means that we need	*/
		/* to perform interpolation between two values in the adjustment table.	*/
		if (index != OPC_INT_UNDEF)
			{
			adjustment_factor = perf_adjustment_table_ptr [index].cont_delay_adj;
			}
		else
			{
			/* Determine the adjustment factors corresponding to these indices.	*/
			lower_pkt_size   = perf_adjustment_table_ptr [lower_index].packet_size;
			lower_adj_factor = perf_adjustment_table_ptr [lower_index].cont_delay_adj;
			higher_pkt_size   = perf_adjustment_table_ptr [higher_index].packet_size;
			higher_adj_factor = perf_adjustment_table_ptr [higher_index].cont_delay_adj;

			/* Get the interpolated value.	*/
			adjustment_factor = lower_adj_factor + 
				(((higher_adj_factor - lower_adj_factor) / (higher_pkt_size - lower_pkt_size)) * 
				 ((higher_pkt_size - input_pksize) / (input_pksize - lower_pkt_size)));
			}
		}
	else
		{
		/* The surrounding node is simulating a lan type other than		*/
		/* ethernet (10T, 100T or 1000X) -- we do not need to perform	*/
		/* any performance adjustments.									*/
		adjustment_factor = 1.0;
		}

	FRET (adjustment_factor);
	}


double
llm_mac_packet_loss_adjustment_factor_get (double input_pksize)
	{
	int			index = OPC_INT_UNDEF;
	double		adjustment_factor = 1.0;
	int			lower_index, higher_index;
	double		lower_adj_factor, higher_adj_factor;
	double		lower_pkt_size, higher_pkt_size;

	/**	Computes a correction factor to be applied to the contention	**/
	/**	delay computed from performance table data lookup. This is		**/
	/**	required because the default performance tables used for the 	**/
	/** contention delay computation has been built using a constant	**/
	/**	packet size, and it is known that system performance changes	**/
	/**	with different packet sizes.									**/
	FIN (llm_mac_packet_loss_adjustment_factor_get (input_pksize));

	/* If the surrounding node is simulating a lan type other than	*/
	/* ethernet (10T, 100T or 1000X) we do not need any performance	*/
	/* adjustments.													*/
	if ((lan_mac_type == LlmC_10BaseT) || (lan_mac_type == LlmC_100BaseT) || (lan_mac_type == LlmC_1000BaseX))
		{
		/* A table is maintained to obtain adjustment factors for packet	*/
		/* loss ratio and contention delay adjustments. These adjustments	*/
		/* are required as the performance table used to model the LAN		*/
		/* behaviour is created using a fixed packet size. This function	*/
		/* returns the index associated with the input packet size that		*/
		/* should be used to obtain the appropriate adjustments.			*/

		/* If the input packet size is less than the minimum packet size	*/
		/* for which we have performance data, use the minimum value.		*/
		if (input_pksize <= 1000.0)
			{
			index = 0;
			}

		else if (input_pksize >= 12000.0)
			{
			index = LlmC_Perf_Adj_Table_Entry_Count - 1;
			}

		else
			{
			/* Determine the index range between which the	*/
			/* specified load resides.						*/
			lower_index = (int) (floor ((input_pksize - 1000.0) / 200.0));
			higher_index = (int) (ceil ((input_pksize - 1000.0) / 200.0));

			/* Check the case if the two indices happen to be the same.	*/
			if (lower_index == higher_index)
				{
				index = lower_index;
				}
			}

		/* If we do not have valid index at this stage, it means that we need	*/
		/* to perform interpolation between two values in the adjustment table.	*/
		if (index != OPC_INT_UNDEF)
			{
			adjustment_factor = perf_adjustment_table_ptr [index].packet_loss_adj;
			}
		else
			{
			/* Determine the adjustment factors corresponding to these indices.	*/
			lower_pkt_size   = perf_adjustment_table_ptr [lower_index].packet_size;
			lower_adj_factor = perf_adjustment_table_ptr [lower_index].packet_loss_adj;
			higher_pkt_size   = perf_adjustment_table_ptr [higher_index].packet_size;
			higher_adj_factor = perf_adjustment_table_ptr [higher_index].packet_loss_adj;

			/* Get the interpolated value.	*/
			adjustment_factor = lower_adj_factor + 
				(((higher_adj_factor - lower_adj_factor) / (higher_pkt_size - lower_pkt_size)) * 
				 ((higher_pkt_size - input_pksize) / (input_pksize - lower_pkt_size)));
			}
		}
	else
		{
		/* The surrounding node is simulating a lan type other than		*/
		/* ethernet (10T, 100T or 1000X) -- we do not need to perform	*/
		/* any performance adjustments.									*/
		adjustment_factor = 1.0;
		}

	FRET (adjustment_factor);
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
	void llm_mac (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_llm_mac_init (int * init_block_ptr);
	void _op_llm_mac_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_llm_mac_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_llm_mac_alloc (VosT_Obtype, int);
	void _op_llm_mac_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
llm_mac (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (llm_mac ());

		{
		/* Temporary Variables */
		double				pkt_svc_time = 0.0;
		Boolean				svc_start = OPC_FALSE;
		LlmT_Queue_Id		queue_id_code = INVALID_QUEUE_INDEX;
		Boolean				queue_empty = OPC_FALSE;
		
		List*				proc_record_handle_list_ptr;
		int					record_handle_list_size = 0;
		OmsT_Pr_Handle		process_record_handle;
		Objid				arp_objid = OPC_OBJID_INVALID;
		LlmT_Queue_Id		queue_index_code = INVALID_QUEUE_INDEX;
		
		int					integer_mac_address = OMSC_AA_AUTO_ASSIGN;
		/* End of Temporary Variables */


		FSM_ENTER ("llm_mac")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (pkt_arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (0, "pkt_arrival", state0_enter_exec, "llm_mac [pkt_arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [pkt_arrival enter execs]", state0_enter_exec)
				{
				/* 	If the event is an arrival of a packet either		*/
				/*	from within the LAN or from outside of the LAN,		*/
				/*	accept and enqueue it. 								*/
				switch (lan_technology)
					{
					case LlmC_Shared_Lan:
						{
						/*	Handle the arriving packet. Enqueue it for	*/
						/*	contention for the shared media. Packets	*/
						/*	are serviced in a FIFO order.				*/
						llm_mac_shared_frame_processing ();
				
						/*	Determine if there is a packet already		*/
						/*	being transmitted on this LAN. This process	*/
						/*	acts like a single server for servicing		*/
						/*	packets in turn.							*/
						if (llm_mac_busy == EthC_Lan_Idle)
							{
							svc_start = OPC_TRUE;
							}
						
						break;
						}
				
					case LlmC_Switched_Lan:
						{
						queue_index_code = llm_mac_pkt_arrival_handle ();
				
						if (queue_index_code == EthC_Int_Mem_Id_Ipfrag)
							{
							/*	Packet is inserted in the IP fragment list 		*/
							/*	and waiting for all IP fragments to arrive.		*/
							/*	Hence service of the packet can not be started.	*/
							svc_start = OPC_FALSE;
							}
						else
							{
							/*	Check if server is ready to start servicing the	*/
							/*	packet.											*/
							svc_start = llm_mac_arrival_serviceable (queue_index_code);
							}
				
						break;
						}
				
					default:
						{
						break;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (pkt_arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "pkt_arrival", "llm_mac [pkt_arrival exit execs]")


			/** state (pkt_arrival) transition processing **/
			FSM_PROFILE_SECTION_IN ("llm_mac [pkt_arrival trans conditions]", state0_trans_conds)
			FSM_INIT_COND (SVC_START)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("pkt_arrival")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "SVC_START", "", "pkt_arrival", "svc_start", "tr_3", "llm_mac [pkt_arrival -> svc_start : SVC_START / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "pkt_arrival", "idle", "tr_61", "llm_mac [pkt_arrival -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "idle", state1_enter_exec, "llm_mac [idle enter execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [idle enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"llm_mac")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "idle", "llm_mac [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [idle exit execs]", state1_exit_exec)
				{
				/*	Check for active ODB trace request.			*/
				llm_mac_trace_active = op_prg_odb_ltrace_active ("llm_mac");
				
				/*	Determine the interrupt type.				*/
				intrpt_type = op_intrpt_type ();
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("llm_mac [idle trans conditions]", state1_trans_conds)
			FSM_INIT_COND (SVC_COMPLETION)
			FSM_TEST_COND (ARRIVAL)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "SVC_COMPLETION", "", "idle", "svc_compl", "tr_6", "llm_mac [idle -> svc_compl : SVC_COMPLETION / ]")
				FSM_CASE_TRANSIT (1, 0, state0_enter_exec, ;, "ARRIVAL", "", "idle", "pkt_arrival", "tr_59", "llm_mac [idle -> pkt_arrival : ARRIVAL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (svc_start) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "svc_start", state2_enter_exec, "llm_mac [svc_start enter execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [svc_start enter execs]", state2_enter_exec)
				{
				switch (lan_technology)
					{
					case LlmC_Shared_Lan:
						{
						/*	Compute packet service time. This is the time taken	*/
						/*	by the packet to contend for the media.				*/
						pkt_svc_time = llm_mac_shared_pkt_svc_time_compute ();
						
						/* 	Schedule an interrupt for this process at this	*/
						/*  time. The packet will be then further processed	*/
						/*	to determine if needs to be forwarded or		*/
						/*	destroyed.										*/
						op_intrpt_schedule_self (op_sim_time () + pkt_svc_time, LlmC_Shared_Lan_Pkt_Svc_Complete);
				
						/*	Indicate that the LAN is now serving a packet.	*/
						llm_mac_busy = EthC_Lan_Busy;
				
						break;
						}
				
					case LlmC_Switched_Lan:
						{
						/*	Obtain the queue which needs to serve the packet.*/
						queue_id_code = llm_mac_active_queue_find (queue_index_code);
				
						/*	Compute packet service time.					*/
						pkt_svc_time = llm_mac_switched_pkt_svc_time_compute (queue_id_code);
				
						/* 	schedule an interrupt for this process at the	*/
						/*  time, lan mac is ready to send the packet. 		*/
						op_intrpt_schedule_self (op_sim_time () + pkt_svc_time, queue_id_code);	
					
						break;
						}
				
					default:
						{
						break;
						}
					}
					
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (svc_start) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "svc_start", "llm_mac [svc_start exit execs]")


			/** state (svc_start) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "svc_start", "idle", "tr_7", "llm_mac [svc_start -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (svc_compl) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "svc_compl", state3_enter_exec, "llm_mac [svc_compl enter execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [svc_compl enter execs]", state3_enter_exec)
				{
				/*	Call procedure to process service completion	*/
				/* 	based on the LAN technology.					*/
				switch (lan_technology)
					{
					case LlmC_Shared_Lan:
						{
						/*	Handle the service completion and determine	*/
						/*	if there are more packets waiting to be		*/
						/*	serviced (i.e., transmnitted) in this LAN.	*/
						queue_empty = llm_mac_shared_svc_completion ();
							
						break;
						}
				
					case LlmC_Switched_Lan:
						{
						/*	Obain the intrpt code. This is the queue	*/ 	
						/*	index code which maps to the queue id		*/
						/* 	from which the packet needs to be removed.	*/
						queue_index_code = op_intrpt_code ();
				
						/*	Handle the service completion for this queue index.	*/
						queue_empty = llm_mac_svc_compl_handle (queue_index_code);	
				
						break;
						}
				
					default:
						{
						break;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (svc_compl) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "svc_compl", "llm_mac [svc_compl exit execs]")


			/** state (svc_compl) transition processing **/
			FSM_PROFILE_SECTION_IN ("llm_mac [svc_compl trans conditions]", state3_trans_conds)
			FSM_INIT_COND (!QUEUE_EMPTY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("svc_compl")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "!QUEUE_EMPTY", "", "svc_compl", "svc_start", "tr_8", "llm_mac [svc_compl -> svc_start : !QUEUE_EMPTY / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "svc_compl", "idle", "tr_9", "llm_mac [svc_compl -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (4, "init", "llm_mac [init enter execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [init enter execs]", state4_enter_exec)
				{
				/*	Initialize all the state variables for 		*/
				/*	this module. 								*/
				llm_mac_sv_init ();
				
				/*  Initialize notification log handles.		*/
				llm_notification_log_init ();
				
				/*	Initialize statistic handles.				*/
				llm_mac_statistics_init ();
				
				/*  Create an ICI to communicate with LLC.      */
				llm_llc_ici_create ();
				
				/*	Register the LAN mac process into the		*/
				/*	model-wide process registry					*/
				llm_mac_process_register ();
				
				/* 	Schedule a self interrupt for this process	*/
				/*	at the current time to allow other ethernet	*/
				/*	MAC addresses to be assigned 				*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"llm_mac")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "init", "llm_mac [init exit execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [init exit execs]", state4_exit_exec)
				{
				/* 	Register the MAC address in a model wide 	*/
				/*	address registry to ensure unique address.	*/
				llm_mac_layer_addressing_init ();
				
				/*	Perform background utilization related		*/
				/*	initializations.							*/
				llm_mac_bgutil_info_init ();
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "init", "reg", "tr_78", "llm_mac [init -> reg : default / ]")
				/*---------------------------------------------------------*/



			/** state (reg) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "reg", state5_enter_exec, "llm_mac [reg enter execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [reg enter execs]", state5_enter_exec)
				{
				/* 	Schedule a self interrupt for this process	*/
				/*	at the current time to allow all Ethernet	*/
				/*	MAC address assignments to be finalized		*/
				/*	before we read our final assigned address	*/
				/*	and register it in the process registry.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"llm_mac")


			/** state (reg) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "reg", "llm_mac [reg exit execs]")
				FSM_PROFILE_SECTION_IN ("llm_mac [reg exit execs]", state5_exit_exec)
				{
				/**	Register this MAC process along with some attribute 	**/
				/**	in the model wide registry. Create a table that 		**/
				/**	contains information for the devices connected with 	**/
				/**	the LAN node through LAN link.							**/
				
				/*	Check for active ODB trace request.						*/
				llm_mac_trace_active = op_prg_odb_ltrace_active ("llm_mac");
				
				/* 	Determine the address assigned to this station.			*/
				if (op_ima_obj_attr_get (mac_attr_objid, "Address", &integer_mac_address) 
					== OPC_COMPCODE_FAILURE)
					{
					llm_mac_error ("Unable to read MAC address attribute.",OPC_NIL,OPC_NIL);
					}
				my_address = integer_mac_address;
				
				/*	Now that we know the address of the surrounding node,	*/
				/*	register it for the process record handle.				*/
				llm_mac_prhandle_attr_set ();
				
				/*	Obtain the arp module objid, and the output stream		*/
				/*	index from LAN to ARP module.							*/
				/* 	Obtain information about the arp module					*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				oms_pr_process_discover (own_id, proc_record_handle_list_ptr, 
					"node objid",	OMSC_PR_OBJID,		own_node_objid, 
					"protocol", 	OMSC_PR_STRING, 	"arp", 
					OPC_NIL);
				
				/*	Obtain the list size of the discovered processes.		*/
				record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
				if (record_handle_list_size > 1)
					{
					/* 	An error should be created if there are more 		*/
					/*	than one arp layer process connected to this		*/
					/*	LAN mac process. 									*/
					llm_mac_error ("Several arp layer processes connected to a single",
						OPC_NIL, OPC_NIL);	
					}
				
				else if (record_handle_list_size == 1)
					{
					process_record_handle = (OmsT_Pr_Handle) 
						op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the module objid for the mac module. 			*/
					oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &arp_objid);
				
					/* 	Deallocate no longer needed process registry 		*/
					/*	information.										*/
					while (op_prg_list_size (proc_record_handle_list_ptr))
						op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
					op_prg_mem_free (proc_record_handle_list_ptr);
					}
				
				/*	Find the streams connected between arp and LAN module.	*/
				if (arp_objid != OPC_OBJID_INVALID)
					{
					oms_tan_neighbor_streams_find (own_id, arp_objid, &instrm_from_arp, &outstrm_to_arp);
					}
				else
					{
					llm_mac_warn ("No ARP layer in this LAN model.", OPC_NIL, OPC_NIL);	
					}
				
				/*	Obtain lan handle from lan layer model registry.		*/
				my_lanhandle = llm_lan_handle_get (own_node_objid);
				
				/*	Update internal device information, lan type, mode 		*/
				/*	and speed in the lan handle.							*/
				if (llm_lan_handle_update (my_lanhandle, internal_mem_count, external_mem_count, 
					lan_mac_type, lan_technology, instrm_from_arp, outstrm_to_arp, my_address) == OPC_COMPCODE_FAILURE) 
					{
					llm_mac_warn ("Unable to update LAN information", OPC_NIL, OPC_NIL);
					}
				
				/*	Update external member information in the lan handle.	*/	
				llm_mac_external_member_update_in_lanhandle (external_mem_count);
				
				/*	Generate a table that maps instrm to external member id.*/
				llm_mac_instrm_to_ext_mem_map ();
				
				/*	Call procedure to allocate memory for  the array that 	*/
				/*	keeps record for each server status. Note that we have	*/
				/*	three servers in the Switch LAN case:					*/
				/*		1. Input packet processing (models the delay		*/
				/*		   associated with inbound packet transmission.)	*/
				/*		2. Switch Processing (model delays based on			*/
				/*		   switch processor speed.)							*/
				/*		3. Output packet processing (models the delay		*/
				/*		   associated with inbound packet transmission.)	*/
				/*	Perform this task only if operating as switched LAN.	*/
				if (lan_technology == LlmC_Switched_Lan)
					{
					llm_mac_server_status_table_create ();
					llm_mac_sw_specific_list_create ();
					llm_mac_outstrm_to_ext_mem_map ();
					}
				
				/* Calculate interframe gap based on LAN speed.			*/
				llm_mac_interface_gap_compute ();
				
				/* Schedule a procedure which will be called for this process at the        */
				/* end of simulation to update background utilization statistics if needed. */
				op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, llm_mac_pk_stats_update_endsim, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (reg) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "reg", "idle", "tr_79", "llm_mac [reg -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (4,"llm_mac")
		}
	}




void
_op_llm_mac_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_llm_mac_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/*	Print LAN table information.		*/
		llm_lan_table_print ();
		
		/*	Print connection table information.	*/
		llm_trans_conn_table_print (my_lanhandle);
		
		/*	Print remote device table.			*/
		llm_mac_remote_device_table_print (); 
		
		/*	Print information about connected	*/
		/*	nodes which are broadcast capable.	*/
		llm_mac_bcast_capable_ext_mem_table_print ();
		
		/*	Print background utilization table.	*/
		oms_bkg_util_table_print ((my_bgutil_info_ptr->max_index+1), my_bgutil_info_ptr->bkg_util_table);
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_llm_mac_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_llm_mac_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_llm_mac_svar function. */
#undef my_address
#undef own_id
#undef own_node_objid
#undef own_prohandle
#undef intrpt_type
#undef intrpt_code
#undef llc_iciptr
#undef own_process_record_handle
#undef lan_mac_type
#undef num_wkstn
#undef my_lanhandle
#undef instrm_from_arp
#undef outstrm_to_arp
#undef instrm_to_ext_mem_map_ptr
#undef outstrm_to_ext_mem_map_ptr
#undef external_mem_count
#undef internal_mem_count
#undef device_count
#undef lan_technology
#undef switching_speed
#undef bgutil_objid
#undef interframe_gap
#undef input_port_server_status
#undef sw_proc_server_status
#undef output_port_server_status
#undef input_port_lptr
#undef sw_proc_lptr
#undef output_port_lptr
#undef ip_frag_struct_ptr
#undef remote_device_table_lptr
#undef remote_device_table_size
#undef bcast_capable_ext_mem_table_lptr
#undef bcast_capable_ext_mem_table_size
#undef min_mac_addr
#undef max_mac_addr
#undef llm_mac_trace_active
#undef ete_delay_stathandle
#undef inbound_bps_stathandle
#undef inbound_pps_stathandle
#undef local_bps_stathandle
#undef local_pps_stathandle
#undef outbound_bps_stathandle
#undef outbound_pps_stathandle
#undef through_bps_stathandle
#undef through_pps_stathandle
#undef my_bgutil_info_ptr
#undef packet_loss_ratio
#undef media_cont_delay
#undef shared_llm_queue_lptr
#undef shared_llm_queue_size
#undef last_bin_end_time
#undef windowed_load_bps_stathandle
#undef this_bin_bit_load
#undef this_bin_pksize_total
#undef this_bin_pkcount
#undef last_bin_avg_pksize
#undef contention_delay_dhandle
#undef llm_mac_busy
#undef shared_bgutil_routed_state_ptr
#undef pk_count_for_stat_update
#undef pk_size_accum_for_stat_update
#undef local_bgutil_routed_state_ptr
#undef local_last_stat_update_time
#undef through_bgutil_routed_state_ptr
#undef through_last_stat_update_time
#undef outbound_bgutil_routed_state_ptr
#undef outbound_last_stat_update_time
#undef inbound_bgutil_routed_state_ptr
#undef inbound_last_stat_update_time
#undef shared_mode_load_gran
#undef llm_pkt_discard_stathandle
#undef lan_perf_table_max_index
#undef shared_llm_perf_table_ptr
#undef bkg_util_shared_q_info_ptr
#undef total_lan_load
#undef previous_packet_service_cmpl_time
#undef perf_adjustment_table_ptr
#undef last_bin_avg_pkt_size
#undef this_bin_pkt_size_counter
#undef this_bin_pkt_counter
#undef oms_aa_handle
#undef reassembly_buffer
#undef min_long_interval
#undef micro_sim_duration
#undef mac_comp_objid
#undef mac_attr_objid
#undef static_bgutil_present
#undef static_bgutil_checked

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_llm_mac_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_llm_mac_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (llm_mac)",
		sizeof (llm_mac_state));
	*init_block_ptr = 8;

	FRET (obtype)
	}

VosT_Address
_op_llm_mac_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	llm_mac_state * ptr;
	FIN_MT (_op_llm_mac_alloc (obtype))

	ptr = (llm_mac_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "llm_mac [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_llm_mac_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	llm_mac_state		*prs_ptr;

	FIN_MT (_op_llm_mac_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (llm_mac_state *)gen_ptr;

	if (strcmp ("my_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_address);
		FOUT
		}
	if (strcmp ("own_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_id);
		FOUT
		}
	if (strcmp ("own_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_objid);
		FOUT
		}
	if (strcmp ("own_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_prohandle);
		FOUT
		}
	if (strcmp ("intrpt_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_type);
		FOUT
		}
	if (strcmp ("intrpt_code" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_code);
		FOUT
		}
	if (strcmp ("llc_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->llc_iciptr);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("lan_mac_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lan_mac_type);
		FOUT
		}
	if (strcmp ("num_wkstn" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_wkstn);
		FOUT
		}
	if (strcmp ("my_lanhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_lanhandle);
		FOUT
		}
	if (strcmp ("instrm_from_arp" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->instrm_from_arp);
		FOUT
		}
	if (strcmp ("outstrm_to_arp" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outstrm_to_arp);
		FOUT
		}
	if (strcmp ("instrm_to_ext_mem_map_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->instrm_to_ext_mem_map_ptr);
		FOUT
		}
	if (strcmp ("outstrm_to_ext_mem_map_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outstrm_to_ext_mem_map_ptr);
		FOUT
		}
	if (strcmp ("external_mem_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->external_mem_count);
		FOUT
		}
	if (strcmp ("internal_mem_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->internal_mem_count);
		FOUT
		}
	if (strcmp ("device_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->device_count);
		FOUT
		}
	if (strcmp ("lan_technology" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lan_technology);
		FOUT
		}
	if (strcmp ("switching_speed" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->switching_speed);
		FOUT
		}
	if (strcmp ("bgutil_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bgutil_objid);
		FOUT
		}
	if (strcmp ("interframe_gap" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->interframe_gap);
		FOUT
		}
	if (strcmp ("input_port_server_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_port_server_status);
		FOUT
		}
	if (strcmp ("sw_proc_server_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sw_proc_server_status);
		FOUT
		}
	if (strcmp ("output_port_server_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->output_port_server_status);
		FOUT
		}
	if (strcmp ("input_port_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_port_lptr);
		FOUT
		}
	if (strcmp ("sw_proc_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sw_proc_lptr);
		FOUT
		}
	if (strcmp ("output_port_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->output_port_lptr);
		FOUT
		}
	if (strcmp ("ip_frag_struct_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_frag_struct_ptr);
		FOUT
		}
	if (strcmp ("remote_device_table_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->remote_device_table_lptr);
		FOUT
		}
	if (strcmp ("remote_device_table_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->remote_device_table_size);
		FOUT
		}
	if (strcmp ("bcast_capable_ext_mem_table_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bcast_capable_ext_mem_table_lptr);
		FOUT
		}
	if (strcmp ("bcast_capable_ext_mem_table_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bcast_capable_ext_mem_table_size);
		FOUT
		}
	if (strcmp ("min_mac_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->min_mac_addr);
		FOUT
		}
	if (strcmp ("max_mac_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_mac_addr);
		FOUT
		}
	if (strcmp ("llm_mac_trace_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->llm_mac_trace_active);
		FOUT
		}
	if (strcmp ("ete_delay_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_delay_stathandle);
		FOUT
		}
	if (strcmp ("inbound_bps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->inbound_bps_stathandle);
		FOUT
		}
	if (strcmp ("inbound_pps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->inbound_pps_stathandle);
		FOUT
		}
	if (strcmp ("local_bps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_bps_stathandle);
		FOUT
		}
	if (strcmp ("local_pps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_pps_stathandle);
		FOUT
		}
	if (strcmp ("outbound_bps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outbound_bps_stathandle);
		FOUT
		}
	if (strcmp ("outbound_pps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outbound_pps_stathandle);
		FOUT
		}
	if (strcmp ("through_bps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->through_bps_stathandle);
		FOUT
		}
	if (strcmp ("through_pps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->through_pps_stathandle);
		FOUT
		}
	if (strcmp ("my_bgutil_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_bgutil_info_ptr);
		FOUT
		}
	if (strcmp ("packet_loss_ratio" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_loss_ratio);
		FOUT
		}
	if (strcmp ("media_cont_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->media_cont_delay);
		FOUT
		}
	if (strcmp ("shared_llm_queue_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->shared_llm_queue_lptr);
		FOUT
		}
	if (strcmp ("shared_llm_queue_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->shared_llm_queue_size);
		FOUT
		}
	if (strcmp ("last_bin_end_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->last_bin_end_time);
		FOUT
		}
	if (strcmp ("windowed_load_bps_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->windowed_load_bps_stathandle);
		FOUT
		}
	if (strcmp ("this_bin_bit_load" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->this_bin_bit_load);
		FOUT
		}
	if (strcmp ("this_bin_pksize_total" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->this_bin_pksize_total);
		FOUT
		}
	if (strcmp ("this_bin_pkcount" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->this_bin_pkcount);
		FOUT
		}
	if (strcmp ("last_bin_avg_pksize" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->last_bin_avg_pksize);
		FOUT
		}
	if (strcmp ("contention_delay_dhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->contention_delay_dhandle);
		FOUT
		}
	if (strcmp ("llm_mac_busy" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->llm_mac_busy);
		FOUT
		}
	if (strcmp ("shared_bgutil_routed_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->shared_bgutil_routed_state_ptr);
		FOUT
		}
	if (strcmp ("pk_count_for_stat_update" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_count_for_stat_update);
		FOUT
		}
	if (strcmp ("pk_size_accum_for_stat_update" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_size_accum_for_stat_update);
		FOUT
		}
	if (strcmp ("local_bgutil_routed_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_bgutil_routed_state_ptr);
		FOUT
		}
	if (strcmp ("local_last_stat_update_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_last_stat_update_time);
		FOUT
		}
	if (strcmp ("through_bgutil_routed_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->through_bgutil_routed_state_ptr);
		FOUT
		}
	if (strcmp ("through_last_stat_update_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->through_last_stat_update_time);
		FOUT
		}
	if (strcmp ("outbound_bgutil_routed_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outbound_bgutil_routed_state_ptr);
		FOUT
		}
	if (strcmp ("outbound_last_stat_update_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outbound_last_stat_update_time);
		FOUT
		}
	if (strcmp ("inbound_bgutil_routed_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->inbound_bgutil_routed_state_ptr);
		FOUT
		}
	if (strcmp ("inbound_last_stat_update_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->inbound_last_stat_update_time);
		FOUT
		}
	if (strcmp ("shared_mode_load_gran" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->shared_mode_load_gran);
		FOUT
		}
	if (strcmp ("llm_pkt_discard_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->llm_pkt_discard_stathandle);
		FOUT
		}
	if (strcmp ("lan_perf_table_max_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lan_perf_table_max_index);
		FOUT
		}
	if (strcmp ("shared_llm_perf_table_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->shared_llm_perf_table_ptr);
		FOUT
		}
	if (strcmp ("bkg_util_shared_q_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bkg_util_shared_q_info_ptr);
		FOUT
		}
	if (strcmp ("total_lan_load" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->total_lan_load);
		FOUT
		}
	if (strcmp ("previous_packet_service_cmpl_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->previous_packet_service_cmpl_time);
		FOUT
		}
	if (strcmp ("perf_adjustment_table_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->perf_adjustment_table_ptr);
		FOUT
		}
	if (strcmp ("last_bin_avg_pkt_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->last_bin_avg_pkt_size);
		FOUT
		}
	if (strcmp ("this_bin_pkt_size_counter" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->this_bin_pkt_size_counter);
		FOUT
		}
	if (strcmp ("this_bin_pkt_counter" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->this_bin_pkt_counter);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
		FOUT
		}
	if (strcmp ("reassembly_buffer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reassembly_buffer);
		FOUT
		}
	if (strcmp ("min_long_interval" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->min_long_interval);
		FOUT
		}
	if (strcmp ("micro_sim_duration" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->micro_sim_duration);
		FOUT
		}
	if (strcmp ("mac_comp_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_comp_objid);
		FOUT
		}
	if (strcmp ("mac_attr_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_attr_objid);
		FOUT
		}
	if (strcmp ("static_bgutil_present" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->static_bgutil_present);
		FOUT
		}
	if (strcmp ("static_bgutil_checked" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->static_bgutil_checked);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

