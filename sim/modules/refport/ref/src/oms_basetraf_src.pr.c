/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_basetraf_src.pr.c (123090 bytes, 3132 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in on sim/atm-spvc, for the ATM SPVC configuration (sim/docs/refport.md, "ATM SPVCs").
 */
/* Process model C form file: oms_basetraf_src.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_basetraf_src_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Make use of the Opnet Model Support package for baseline traffic generation. */
#include <oms_basetraf_ext.h>

/* IP addresses are used for identifying IP traffic sources and sinks. */
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_support.h>

/* Make use of the Opnet Model Support package for process registry. */
#include <oms_pr.h>

/* Get the symbolic constant for OMSC_BGUTIL_ENCAP_FLAG_INDEX. */
#include <oms_bgutil.h>

/* Route record functionality is now in oms_rr.	*/
#include <oms_rr.h>

#include <ip_dgram_sup.h>
#include <ip_higher_layer_proto_reg_sup.h>
#include <oms_tan.h>

/* For parent-to-child memory shared with ams_basetraf process model	*/
#include "ams_basetraf_defs.h"

/* For parent-to-child memory shared with frms_frad_mgr process model	*/
#include "frms_interfaces_v2.h"

/* For parent-to-child memory shared with fc_trans process model		*/
#include "fc_basetraf.h"
#include "fc_supp.h"

#include "oms_log_support.h"

/* VRF support.	*/
#include "ip_rte_support.h"
#include "ip_vrf_table.h"

/* Define the margin of safety for the hold_time used to calculate the 	*/
/* expiration time of basetraf traffic.	 Use a 20% safety margin with   */
/* redundant packets; use a 1% safety margind with non-redundant packets*/
#define HOLD_TIME_SAFETY_FRACTION_REDUN 0.20
#define HOLD_TIME_SAFETY_FRACTION_NON_REDUN 0.01 

/* Define the number of tracer packets we send per given period of 		*/
/* constant utilization.  We repeat packets to provide robustness in 	*/
/* the case of a packet being dropped, as well as increasing the 		*/
/* response to a change in routing.										*/
#define BASETRAF_PKT_REPEAT_NUM 10

/* Defaults for demand attributes used during parsing the demand		*/
/* configurations.														*/
#define DEFAULT_TRAFFIC_DURATION 	-1.0
#define DEFAULT_PKS_PER_INTERVAL 	-1
#define DEFAULT_GROWTH_FACTOR 		-1.0

/* State transition macros. */
#define AGENDA_EMPTY		(traffic_agenda.event_count == 0)
#define AGENDA_EXHAUSTED    (traffic_agenda.event_index == traffic_agenda.event_count)
#define NO_ADDRESS       	(address_compcode == OPC_COMPCODE_FAILURE)

/* Tracing information */
#define LTRACE_ACTIVE		((op_prg_odb_ltrace_active (trace_name)) || \
							 (op_prg_odb_ltrace_active ("oms_basetraf_src")) || \
							 (op_prg_odb_ltrace_active ("basetraf")))

/* Static variables for the getting and retaining the simulation	*/
/* attribute specifying the time to delay background traffic 		*/
/* to allow the routing tables time to stabilize.					*/ 
static Boolean				found_sim_basetraf_delay = OPC_FALSE;
static double				sim_basetraf_delay = 150.0;

/* Static varaible to store the traffic growth factor. 				*/
static double				traffic_growth_factor = 0.0;

/* Define the number of tracer packets we send per given period of */
/* constant utilization.                                           */
static int					basetraf_pkt_repeat_num;

/* Define if tracer packets are redundant and overlap. */
static int					basetraf_pkt_redundant;

/* Flag to ensure that oms_rr_callback_register is called only once	*/
/* by this process and NOT once by each instance of the process.	*/
static Boolean				rr_callback_registered 	= OPC_FALSE;

/* Log handle for various config warnings/errors.	*/
static Log_Handle		config_log_handle;
static Boolean			config_log_handle_not_created = OPC_TRUE;
   

typedef struct
	{
	int						iteration;
	OmsT_Basetraf_Event*	traf_event_ptr;
	} OmsT_Destination_Status;

typedef struct OmsT_Conv_Addr_Info
	{
	InetT_Address			src_addr;
	InetT_Address			dest_addr;
	InetT_Address			actual_src_addr;
	InetT_Address			actual_dest_addr;
	const char*				failure_reason_str;
	} OmsT_Conv_Addr_Info;

static Boolean
oms_basetraf_rr_info_request (IpT_Conversation_Info* conversation_ptr);

static void
atm_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr, 
    int dest_index, Packet * demand_pkptr, OpT_Packet_Size packet_size);

static void
ip_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr, 
	OmsT_Bgutil_Tracer_Packet_Info* trc_pkt_info_ptr, int conn_class, 
	Packet* demand_pkptr, OpT_Packet_Size packet_size); 

static void
fc_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr, 
    int dest_index);

static void
fr_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr);

static void
oms_basetraf_src_error (const char* msg);

static void
oms_basetraf_state_info_create (void);

static void
oms_basetraf_packet_generate (void);

static void
oms_basetraf_explicit_traffic_params_update (OmsT_Basetraf_Conversation_Info* conversation_ptr, 
	OmsT_Basetraf_Event* traf_event_ptr, int dest_index);

static void
oms_basetraf_explicit_packet_generate (OmsT_Basetraf_Conversation_Info* conversation_ptr, 
	OmsT_Basetraf_Event* traf_event_ptr, int dest_index);

static OmsT_Basetraf_Demand_Stat_Info *
oms_basetraf_demand_stat_info_init (Objid demand_id);

static Compcode
oms_basetraf_node_addr_get (Objid node_objid, OmsT_Protocol protocol, void* addr_ptr);

static OmsT_Basetraf_Agenda
oms_basetraf_agenda_build (Objid module_objid, OmsT_Protocol protocol, 
    double initial_offset, double max_dispersal_offset, double scaling_factor);

static void
oms_basetraf_invalid_demand_rr_info_update (OmsT_Basetraf_Conversation_Info* conversation_ptr, 
	const char* dest_hname, const char* reason_str);

static Compcode 
oms_basetraf_ip_address_info_read (OmsT_Basetraf_Conversation_Info* conversation_ptr,
	Boolean is_src_to_dest_traffic, const char** reason_sptr);

static void
oms_basetraf_demand_start_time_log_write (Objid demand_objid);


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
	InetT_Address	          		my_ip_addr                                      ;
	Objid	                  		my_id                                           ;
	int	                    		my_process_id                                   ;
	Prohandle	              		my_process_handle                               ;
	Prohandle	              		parent_prohandle                                ;
	OmsT_Basetraf_Agenda	   		traffic_agenda                                  ;
	Ici**	                  		to_ip_ici_array                                 ;
	Compcode	               		address_compcode                                ;
	OmsT_Destination_Status*			destination_array                               ;
	Stathandle	             		ete_delay_stathndl                              ;	/* Stathandle to store the End to End delay statistics of all the */
	                        		                                                	/* tracer packet that originate from this node.                   */
	IpT_Ptc_Memory*	        		ip_ptc_mem_ptr                                  ;	/* Memory shared between this process and the child     */
	                        		                                                	/* processes. Its purpose is to provide a method of     */
	                        		                                                	/* distinguishing the child from which the process was  */
	                        		                                                	/* invoked, and receiving a packet in this process from */
	                        		                                                	/* the invoker child process.                           */
	                        		                                                	/*                                                      */
	                        		                                                	/* ONLY USED WHEN INVOKED FROM IP_RTE_V4!!!             */
	OmsT_Protocol	          		my_protocol                                     ;
	void*	                  		my_addr_ptr                                     ;
	char	                   		trace_name [20]                                 ;
	AmsT_Basetraf_Oms_Ptc_Mem*			atm_ptc_mem_ptr                                 ;	/* Memory shared between this process and the child     */
	                        		                                                	/* processes. Its purpose is to provide a method of     */
	                        		                                                	/* distinguishing the child from which the process was  */
	                        		                                                	/* invoked, and receiving a packet in this process from */
	                        		                                                	/* the invoker child process.                           */
	                        		                                                	/*                                                      */
	                        		                                                	/* ONLY USED WHEN INVOKED FROM ATM_BASETRAF_SRC!!!      */
	int	                    		my_atm_addr                                     ;
	double*	                		generation_index_ptr                            ;	/* Monotonicaly increasing index to be able to distinguish each */
	                        		                                                	/* generated bgutil tracer packet if these have to be split     */
	                        		                                                	/* due to multiple equal paths to the destination.              */
	FcT_Basetraf_Ptc_Mem*	  		fc_ptc_mem_ptr                                  ;	/* Memory shared between this process and the parent    */
	                        		                                                	/* processes. Its purpose is to provide a method of     */
	                        		                                                	/* distinguishing the child from which the process was  */
	                        		                                                	/* invoked, and receiving a packet in this process from */
	                        		                                                	/* the invoker child process.                           */
	FcT_Port_Address	       		my_fc_addr                                      ;
	IpT_Rte_Module_Data*	   		iprmd_ptr                                       ;
	} oms_basetraf_src_state;

#define my_ip_addr              		op_sv_ptr->my_ip_addr
#define my_id                   		op_sv_ptr->my_id
#define my_process_id           		op_sv_ptr->my_process_id
#define my_process_handle       		op_sv_ptr->my_process_handle
#define parent_prohandle        		op_sv_ptr->parent_prohandle
#define traffic_agenda          		op_sv_ptr->traffic_agenda
#define to_ip_ici_array         		op_sv_ptr->to_ip_ici_array
#define address_compcode        		op_sv_ptr->address_compcode
#define destination_array       		op_sv_ptr->destination_array
#define ete_delay_stathndl      		op_sv_ptr->ete_delay_stathndl
#define ip_ptc_mem_ptr          		op_sv_ptr->ip_ptc_mem_ptr
#define my_protocol             		op_sv_ptr->my_protocol
#define my_addr_ptr             		op_sv_ptr->my_addr_ptr
#define trace_name              		op_sv_ptr->trace_name
#define atm_ptc_mem_ptr         		op_sv_ptr->atm_ptc_mem_ptr
#define my_atm_addr             		op_sv_ptr->my_atm_addr
#define generation_index_ptr    		op_sv_ptr->generation_index_ptr
#define fc_ptc_mem_ptr          		op_sv_ptr->fc_ptc_mem_ptr
#define my_fc_addr              		op_sv_ptr->my_fc_addr
#define iprmd_ptr               		op_sv_ptr->iprmd_ptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_basetraf_src_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_basetraf_src_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif


static void
oms_basetraf_state_info_create (void)
	{
	int 		i;
	Compcode	status_code;

	FIN (oms_basetraf_state_info_create ());

	/* Allocate an array containing state information for each 	*/
	/* of this source's destinations.  							*/
	destination_array = (OmsT_Destination_Status*) 
		op_prg_mem_alloc (traffic_agenda.num_conversations * sizeof (OmsT_Destination_Status));

	/* Initialize the elements in the array.					*/
	for (i = 0; i < traffic_agenda.num_conversations; i++)
		{
		destination_array [i].iteration = 0;
		destination_array [i].traf_event_ptr = OPC_NIL;
		}
	
	if (my_protocol == OmsC_Protocol_ATM)
		{
		/* The ams_basetraf_src needs to know how many conversations	*/
		/* originate from this source.									*/
		atm_ptc_mem_ptr->num_conversations = traffic_agenda.num_conversations;
		}

	/* Move to the next event in the agenda and schedule an interrupt	*/
	/* to send a packet at that time. If that event happens to be for	*/
	/* the current time, that's OK -- we will still deal with it in the	*/
	/* next event. 														*/
	status_code = oms_basetraf_next_event_schedule (&traffic_agenda);

	FOUT;
	}


static void
oms_basetraf_packet_generate (void)
	{
	int									dest_index_code;
	OmsT_Basetraf_Event*				traf_event_ptr;
	double								sub_interval_duration;
	double								traf_event_duration;
	double                              current_time;
	Packet*								tracer_pk;
    Boolean                             generate_explicit_packet = OPC_FALSE; 
    Boolean                             new_interval = OPC_FALSE; 
	
	int									num_of_tracer_pks;
    OmsT_Basetraf_Conversation_Info*	conversation_ptr;
	OmsT_Bgutil_Tracer_Packet_Info*		trc_pkt_info_ptr;
	OmsT_Source_Type					source_type = OmsC_Source_Undefined;	
	OmsT_Basetraf_Demand_Stat_Info*     stat_info_ptr = OPC_NIL;
    char								dest_hname [OMSC_HNAME_MAX_LEN];
	Compcode							address_status;	

	/* For logging debugging information */
	char				src_str  [OMSC_HNAME_MAX_LEN];
	char				dest_str [OMSC_HNAME_MAX_LEN];
	char				msg0 [512];
	char				msg1 [512];
	char				msg2 [512];
	char				msg3 [512];
	const char*			reason_str;	
	
	FIN (oms_basetraf_packet_generate ());

	/* When we reach this state, we are done building the traffic agendas.	*/

	/* The interupt code will be less than 0 if this event was scheduled	*/
	/* by oms_basetraf_next_event_schedule.  This the first event to 		*/
	/* process a traf_event_ptr.  In this case, we will schedule events to 	*/
	/* finish processing the event.  In those events, the interupt code		*/
	/* will be the index of the destination in the destination_array.		*/
	dest_index_code = op_intrpt_code ();

	if (dest_index_code == OPC_INT_INFINITY)
		{
		/* Get the traffic event pointer from the oms basetraf package.		*/
		traf_event_ptr = oms_basetraf_event_data_get (&traffic_agenda);
	
		/* Store this traffic agenda in our destination array.				*/
		/* Take note.  This is assuming that the oms_basetraf package		*/
		/* will not deallocate this traf_event_ptr.							*/
		dest_index_code = traf_event_ptr->conversation_index;
		destination_array [dest_index_code].traf_event_ptr = traf_event_ptr;

		new_interval = OPC_TRUE;
		
		/* Move to the next event in the agenda and schedule an interrupt	*/
		/* to send a packet at that time. If that event happens to be for	*/
		/* the current time, that's OK -- we will still deal with it in the	*/
		/* next event. 														*/
		oms_basetraf_next_event_schedule (&traffic_agenda);
		}
	else if (dest_index_code < 0)
		{
        /* This is a request to generate an explicit packet. */
        generate_explicit_packet = OPC_TRUE;

		/* In this case the destination index is encoded as */
	   	/* a negative of the interrupt code shifted by one. */
		/* Destination 0 is encoded as (-1), destination 1  */
		/* as (-2), destination 2 as (-3), etc.             */
		dest_index_code = (- dest_index_code) - 1;
		
		/* Get the traffic pointer from our destination array.	*/
		traf_event_ptr = destination_array [dest_index_code].traf_event_ptr;
		}
	else 
		{	
		/* Get the traffic pointer from our destination array.				*/
		traf_event_ptr = destination_array [dest_index_code].traf_event_ptr;
		}
	
	conversation_ptr = &(traffic_agenda.conversation_info_array [dest_index_code]);

	/* If the protocol is IP, then the addresses are not resolved at time	*/
	/* zero. Call the function that will read and resolve the source and 	*/
	/* destination address.													*/		
	if (OmsC_Protocol_IP == my_protocol)
		{
		address_status = oms_basetraf_ip_address_info_read (conversation_ptr, 
			(traf_event_ptr->end_time != OMSC_BASETRAF_DEST_TO_SRC_EVENT),
			&reason_str); 

		/* If the addresses are bad, then we cannot send a tracer packet.	*/
		/* Add information to the route browser regarding this issue.		*/
		 if (address_status == OPC_COMPCODE_FAILURE)
			 {
			 if (oms_basetraf_rr_info_request ((IpT_Conversation_Info *) conversation_ptr->protocol_info) == OPC_TRUE)
				{
				char msg [1024];
				sprintf (msg, "Incomplete (%s)", reason_str);
				oms_tan_hname_get(conversation_ptr->dest_objid, dest_hname); 
				oms_basetraf_invalid_demand_rr_info_update (conversation_ptr, dest_hname, msg);
				}
			 FOUT;
			}		
		}

    if (new_interval && (conversation_ptr->explicit_traffic_ratio > 0.0))	
		{
		oms_basetraf_explicit_traffic_params_update (conversation_ptr, traf_event_ptr,
			dest_index_code);
		}
	
    if (generate_explicit_packet)
		{
		oms_basetraf_explicit_packet_generate (conversation_ptr, traf_event_ptr,
			dest_index_code);

		FOUT;
		}
	
    /* Get the current simulation time. */
	current_time = op_sim_time ();
	
	if (traf_event_ptr->end_time != OMSC_BASETRAF_DEST_TO_SRC_EVENT)
		{
		/* This is not a special destination to src event. 					*/ 

		/* If the traffic mix is set to "All Explicit", then do not send	*/
		/* an empty bgutil tracer packet.									*/
		if (conversation_ptr->explicit_traffic_ratio == 1.0)
			FOUT;

		/* Obtain the number of tracer packets per interval for this flow.*/
		num_of_tracer_pks = conversation_ptr->tracer_pks_per_interval;
		
		/* If the number of tracer packets for this flow is set to default   */
		/* use the number of packets specified in the simulation attributes. */
		if (num_of_tracer_pks == OMSC_BASETRAF_DEFAULT_NUM_TR_PKTS)
			num_of_tracer_pks = basetraf_pkt_repeat_num;
		
		/* Calculate the duration during which these traffic values prevail	*/
		/* traf_event_duration is the length of the interval as specified	*/
		/* by oms basetraf.													*/
		traf_event_duration = traf_event_ptr->end_time - traf_event_ptr->start_time;
		
		/* Over traf_event_duration, we will send out 1 or more repeat tracer */
		/* packet, each of which contain traffic information valid for a sub  */
		/* interval of traf_event_duration.  This is not strictly neccesary   */
		/* (each of these tracer packets contain the same traffic data), but  */
		/* we send num_of_tracer_pks repeated packets to get statistically    */ 
		/* significant results for the Background Traffic Delay statistic, as */
		/* well as to improve the response to a change in routing. Each sub   */
		/* interval overlaps with the next sub interval to provide robustness */
		/* in the case of a packet being dropped. Determine now the length of */
		/* this sub interval.												  */
		if (basetraf_pkt_redundant == 0)
			{
			/* Each tracer packet does not overlap with other tracer packets.	*/
			sub_interval_duration = (traf_event_duration / num_of_tracer_pks) *
				(1 + HOLD_TIME_SAFETY_FRACTION_NON_REDUN);
			}
		else
			{
			/* Each tracer packet overlaps with the following packet. */
			if (destination_array [dest_index_code].iteration + 1 == num_of_tracer_pks)
				{
				/* This is the last sub interval for this basetraf event so  */
				/* we don't have a next sub interval. Include a little extra */
			    /* safety padding in case the first packet of the next 		 */
				/* basetraf event is a little late.							 */
				sub_interval_duration = (traf_event_duration / num_of_tracer_pks) *
					(1 + HOLD_TIME_SAFETY_FRACTION_REDUN);
				}
			else
				{
				/* There is a next sub interval.  Set this 					*/
				/* sub_interval_duration to partially overlap with the next */
				/* sub interval, plus the safety padding.   				*/
				sub_interval_duration = (2 * (traf_event_duration / num_of_tracer_pks)) *
					(1 + HOLD_TIME_SAFETY_FRACTION_REDUN / 2);
				}
			}
		
		/* If there is no persistent period for this traffic, ignore it. */
		if (sub_interval_duration > 0.0)
			{
			/* Obtain appropriate bandwidth,destination,and hold-time information.*/
			/* Create a 'tracer packet' that contains this traffic specification. */
			tracer_pk = op_pk_create_fmt ("bgutil_tracer");
			if (tracer_pk == OPC_NIL)
				op_sim_end ("Error from OMS basetraf src process model (oms_basetraf_src):",
				"Unable to create bgutil_tracer packet format.", "","");
			
			/* Allocate memory for the tracer packet info struct. */
			trc_pkt_info_ptr = oms_basetraf_support_tracer_pk_mem_alloc (); 
			
			trc_pkt_info_ptr->src_objid = my_id;
			trc_pkt_info_ptr->dest_objid = conversation_ptr->dest_objid;
			trc_pkt_info_ptr->flow_id = conversation_ptr->at_src_flow_id;
			trc_pkt_info_ptr->conversation_info = conversation_ptr;
			
			/* We need to set the "hold_time" for the traffic which is used */
			/* in other models to set the expiration time of this traffic.	*/
			/* We want traffic to be valid for slightly longer than the 	*/
			/* duration specified by the basetraf event to give a margin of */
			/* safety in case the bgutil_tracer packet is delayed when 		*/
			/* traveling the network.	 									*/
			trc_pkt_info_ptr->hold_time = sub_interval_duration;
		
			/* Assign amount of traffic this tracer packet reprsents. */
			trc_pkt_info_ptr->bandwidth = traf_event_ptr->bits_per_sec * 
				(1.0 - conversation_ptr->explicit_traffic_ratio);
			trc_pkt_info_ptr->packets_per_sec = traf_event_ptr->packets_per_sec *
				(1.0 - conversation_ptr->explicit_traffic_ratio);

			trc_pkt_info_ptr->pk_size_std_dev = conversation_ptr->pk_size_std_dev;
			trc_pkt_info_ptr->ete_delay_stathandle_ptr = &ete_delay_stathndl;
			
			/* Assign generation index to this packet.						*/
			/* This index is used to recognize all the pieces that end up 	*/
			/* at the receiving end if multiple equal paths are available.	*/
			trc_pkt_info_ptr->generation_idx = (*generation_index_ptr);
			(*generation_index_ptr) = (*generation_index_ptr) + 1;

			/* Set the packet size and packet inter-arrival time PDF info */
			trc_pkt_info_ptr->pk_size_pdf = conversation_ptr->pk_size_pdf;
			trc_pkt_info_ptr->pk_size_var = conversation_ptr->pk_size_var;
			trc_pkt_info_ptr->ia_time_pdf = conversation_ptr->ia_time_pdf;
			trc_pkt_info_ptr->ia_time_var = conversation_ptr->ia_time_var;
			
			/* Set the segmentation/overhead starting layer. */
			trc_pkt_info_ptr->start_overhead_at_layer = conversation_ptr->start_overhead_at_layer;
			
			/* Set the atm overhead modeling mode. */
			trc_pkt_info_ptr->model_atm_overhead = conversation_ptr->model_atm_overhead;
			
			 /* Set the tracer packet field    */
			op_pk_nfd_set (tracer_pk, "trac_pkt_info_ptr", trc_pkt_info_ptr,  
				oms_basetraf_support_tracer_pk_copy_proc, oms_basetraf_support_tracer_pk_dealloc_proc, 0);

			/* Set the source type in the packet */
			if (my_protocol == OmsC_Protocol_IP)
				source_type = OmsC_Source_IP; 
			else if (my_protocol == OmsC_Protocol_ATM)
				source_type = OmsC_Source_ATM;
			else if (my_protocol == OmsC_Protocol_FC)
				source_type = OmsC_Source_FC;
			else if (my_protocol == OmsC_Protocol_FR)
				source_type = OmsC_Source_FR;
			
			op_pk_nfd_set(tracer_pk, "src_type", source_type);

			
			if (LTRACE_ACTIVE)
				{
				/* Print out debugging information. */
				sprintf (msg0, "Generating background utilization tracer packet (" SIMC_PK_ID_FMT ")", op_pk_id (tracer_pk));
				op_prg_odb_print_major (msg0, OPC_NIL);
			
				oms_tan_hname_get (my_id, src_str);	
				oms_tan_hname_get (conversation_ptr->dest_objid, dest_str);
				sprintf (msg1, "Conversation from src (%s) to dest (%s).", src_str, dest_str);
				sprintf (msg2, "Repeating tracer packet for iteration (%d).", destination_array [dest_index_code].iteration);
				op_prg_odb_print_minor (msg1, msg2, OPC_NIL);
				
				op_prg_odb_print_minor ("            bits/sec             pks/sec     pk size std dev           hold time", OPC_NIL);
				op_prg_odb_print_minor ("            ========             =======     ===============           =========", OPC_NIL);
				sprintf (msg3, "%20.5f %19.5f %19.3f %19.3f", 
					traf_event_ptr->bits_per_sec, 
					traf_event_ptr->packets_per_sec,  
					conversation_ptr->pk_size_std_dev, 
					sub_interval_duration);
				op_prg_odb_print_minor (msg3, OPC_NIL);
				}
		
			/* Tag the tracer packet as special so that we can find it efficiently*/
			/* in models that need to make use of this traffic information.		  */
			op_pk_encap_flag_set (tracer_pk, OMSC_BGUTIL_ENCAP_FLAG_INDEX);
			
			/* Cache the stat_info_ptr. */
			stat_info_ptr = conversation_ptr->stat_info_ptr;

			/* Update the traffic received stats. */
			if (stat_info_ptr != OPC_NIL)
				{
				OmsT_Bgutil_Routed_State*    sent_bg_routed_state;

	        	/* Obtain the global sent routed state.      */
				/* Create a new state if one does not exist. */
		        sent_bg_routed_state = 
					oms_bgutil_demand_sent_stat_routed_state_get (OPC_TRUE);
				
				oms_bgutil_stats_update_for_flow (
					conversation_ptr->demand_objid, 
					&stat_info_ptr->last_sent_stat_update_time,	
					sent_bg_routed_state, OPC_NIL, &stat_info_ptr->traff_sent_pps_hndl, 
					OPC_NIL,  &stat_info_ptr->traff_sent_bps_hndl);
				
				
				stat_info_ptr->last_sent_stat_update_time = current_time;
				
				/* Write the traffic received statistics. */
				op_stat_write (stat_info_ptr->traff_sent_bps_hndl, 1.0);
				op_stat_write (stat_info_ptr->traff_sent_bps_hndl, 0.0);
				op_stat_write (stat_info_ptr->traff_sent_pps_hndl, 1.0);
				op_stat_write (stat_info_ptr->traff_sent_pps_hndl, 0.0);

				/* Update the global received routed state. */
				oms_bgutil_new_tracer_info_update (sent_bg_routed_state, OPC_NIL, 
					current_time, 1.0, OPC_NIL, OPC_NIL, OPC_NIL, OmsC_Bgutil_Get_Prev,
				    trc_pkt_info_ptr);
				}

			/* Traffic events store addresses as pointers because they handle */
			/* many different types of addresses; cast to our specific form.  */
			if (my_protocol == OmsC_Protocol_IP)
				{
				/* Create an ip3_dgram packet, encapsulate the tracer packet, */
				/* and send it to ip to be routed to the network. 			  */
				ip_basetraf_src_pk_send (tracer_pk, conversation_ptr, 
					trc_pkt_info_ptr, 0, OPC_NIL, 0);
				}
			
			else if (my_protocol == OmsC_Protocol_ATM)
				{
				/* Create an ams_tracer_encap packet, encapsulate the tracer */
				/* packets, and send it to ATM to be sent on the network.	*/
				atm_basetraf_src_pk_send (tracer_pk, conversation_ptr, dest_index_code,
					OPC_NIL, 0);
				}
			else if (my_protocol == OmsC_Protocol_FC)
				{
				/* Create a new fc_tracer_encap_pkt, encapsulate the tracer pkts */
				/* and send it to FC trans to be sent onto the network		     */
				fc_basetraf_src_pk_send (tracer_pk, conversation_ptr, dest_index_code);
				}
			else if (my_protocol == OmsC_Protocol_FR)
				{
				/* Create a new frame relay tracer and send it to the FR layer. */ 
				fr_basetraf_src_pk_send (tracer_pk, conversation_ptr);
				}
			}
		
		/* Schedule the next event if necessary.							*/
		/* First increment the iteration count for this destination.		*/
		destination_array [dest_index_code].iteration++;
		
		if (destination_array [dest_index_code].iteration < num_of_tracer_pks)
			{	
			/* We want the next event for processing this traf_event_ptr to   */
			/* to occur after the length of the specified interval divided by */
			/* the number of smaller intervals.								  */
			
			/* Schedule the next event to process this traf_event_ptr.		*/
			op_intrpt_schedule_self (traf_event_duration / num_of_tracer_pks + current_time,
				dest_index_code);
			}
		else
			{
			/* We have finished processing this traf_event_ptr.		*/
			/* Reset the iteration count for this destination.		*/
			/* If there is another event for this destination, it 	*/
			/* will have already been scheduled by 					*/
			/* oms_basetraf_next_event_schedule.					*/
			destination_array [dest_index_code].iteration = 0;
		    }
		}
	else
		{
		/* The traf_event_ptr->end_time indicates this is a dest to src		*/
		/* event.															*/
	
		/* Certain routing nodes (e.g. bridges) will broadcast 				*/
		/* packets addressed to nodes which have been silent for the entire */ 
		/* simulation. To avoid having basetraf traffic broadcasted, we 	*/
		/* will have every basetraf destination send a packet to each of	*/
		/* its sources.  This traffic event is one of these destination		*/
		/* to source events.												*/
	
		if (LTRACE_ACTIVE)
			{
			/* Print out debugging information. */
			op_prg_odb_print_major ( "Generating Destination to Source packet", OPC_NIL);
			
			oms_tan_hname_get (my_id, src_str);	
			oms_tan_hname_get (traffic_agenda.conversation_info_array [dest_index_code].dest_objid, dest_str);
			sprintf (msg1, "Conversation from dest (%s) to src (%s).", src_str, dest_str);
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
		
		/* Traffic events store addresses as pointers because they handle many	*/
		/* different types of addresses; cast to our specific form. 			*/
		if (my_protocol == OmsC_Protocol_IP)
			{
			/* Create an ip3_dgram packet and send it to ip to be routed to the  */
			/* network. We don't encapsulate a bgutil_tracer packet because this */
			/* traffic's reason for existence is merely to be routed through the */
			/* network.														 	 */
			ip_basetraf_src_pk_send (OPC_NIL, conversation_ptr, OPC_NIL, 0,
			   	OPC_NIL, 0);
			}
		
		else if (my_protocol == OmsC_Protocol_ATM)
			{
			/* Create an ams_tracer_encap packet and send it to ATM to be 	*/
			/* sent on the network. We don't encapsulate a bgtuil_tracer 	*/
			/* packet because this traffic's reason for existance is merely */
			/* to be routed through the network.							*/
			atm_basetraf_src_pk_send (OPC_NIL, conversation_ptr, dest_index_code,
				OPC_NIL, 0);
			}
		else if (my_protocol == OmsC_Protocol_FC)
			{
			/* Create the fc_tracer_encap pakcet and send it to FC trans to be */
			/* sent onto the network. We don't excapsulate the bgutil tracer   */
			/* packet because this traffic's reason for existance is merely to */
			/* be routed through the network.                                  */
			fc_basetraf_src_pk_send (OPC_NIL, conversation_ptr, dest_index_code);
			}		
		}

	FOUT;
	}


static void
oms_basetraf_explicit_traffic_params_update (OmsT_Basetraf_Conversation_Info* conversation_ptr, 
	OmsT_Basetraf_Event* traf_event_ptr, int dest_index)
	{
	double    new_avg_pk_size;
	double    new_avg_ia_time;
    double    arrival_time; 

    OmsT_Basetraf_Explicit_Traf_Params * expl_traf_params_ptr = OPC_NIL;

    /* The function loads and updates the traffic parameters    */
    /* for generating explicit traffic out of a traffic demand. */
    /* The function is called at the beginning of each interval */
	/* in the traffic profile configured on the demand.         */
	FIN (oms_basetraf_explicit_traffic_params_update (<args>));

	/* Exit if no traffic in this interval. */
    if ((traf_event_ptr->packets_per_sec <= 0.0) || 
		(traf_event_ptr->bits_per_sec <= 0.0))
   		FOUT;

	/* Get the explicit traffic generation parameters. */
	expl_traf_params_ptr = conversation_ptr->explicit_traffic_params_ptr;
	
    if (expl_traf_params_ptr == OPC_NIL)
		{
        /* Allocate memory to store the traffic parameters. */
        expl_traf_params_ptr = (OmsT_Basetraf_Explicit_Traf_Params *)
		   	op_prg_mem_alloc (sizeof (OmsT_Basetraf_Explicit_Traf_Params));
	
        /* Initialize the struct members. */
		expl_traf_params_ptr->avg_pk_size = -1.0;
		expl_traf_params_ptr->avg_ia_time = -1.0;
		expl_traf_params_ptr->ia_time_dist_handle = OPC_NIL;
		expl_traf_params_ptr->pk_size_dist_handle = OPC_NIL;
		
		conversation_ptr->explicit_traffic_params_ptr = expl_traf_params_ptr;
		}
	
	/* Calculate the new averages. */
    new_avg_pk_size = traf_event_ptr->bits_per_sec / traf_event_ptr->packets_per_sec;
    new_avg_ia_time = 1.0 / traf_event_ptr->packets_per_sec;  
		
    /* Update the packet size distribution. */
	oms_bgutil_distribution_update (&expl_traf_params_ptr->pk_size_dist_handle, 
		conversation_ptr->pk_size_pdf, new_avg_pk_size, &expl_traf_params_ptr->avg_pk_size, 
		conversation_ptr->pk_size_var); 
	
    /* Update the interarrival time distribution. */
	oms_bgutil_distribution_update (&expl_traf_params_ptr->ia_time_dist_handle, 
		conversation_ptr->ia_time_pdf, new_avg_ia_time, &expl_traf_params_ptr->avg_ia_time, 
		conversation_ptr->ia_time_var);
   	
	/* Calculate the first packet arrival time. */
    arrival_time = op_sim_time () + oms_bgutil_ia_time_compute_core
	   	(expl_traf_params_ptr->ia_time_dist_handle);
	
	
	/* Schedule the first packet arrival. */
	if (arrival_time < traf_event_ptr->end_time)
		{
		/* Use negative interrupt code to signify that this is an explicit       */
		/* packet. Destination index is encoded as a negative of the interrupt   */
		/* code shifted  by one. Destination 0 is encoded as (-1), destination 1 */
		/* as (-2), destination 2 as (-3), etc.                                  */
		op_intrpt_schedule_self (arrival_time, (-dest_index - 1));
		}
	
    FOUT;
	}

static void
oms_basetraf_explicit_packet_generate (OmsT_Basetraf_Conversation_Info* conversation_ptr, 
	OmsT_Basetraf_Event* traf_event_ptr, int dest_index)
	{
    double            arrival_time;
	double            current_time;
    Packet *          demand_pk;
	
	OpT_Packet_Size   packet_size;
	OmsT_Source_Type				source_type = OmsC_Source_Undefined;	
	OmsT_Demand_Packet_Info *       demand_info_ptr = OPC_NIL;
	OmsT_Basetraf_Demand_Stat_Info* stat_info_ptr = OPC_NIL;
	
	OmsT_Basetraf_Explicit_Traf_Params * expl_traf_params_ptr = OPC_NIL;

    /* Function creates a new explicit packet and gives it to   */
	/* the appropriate parent process. Schedules a new arrival. */
	FIN (oms_basetraf_explicit_packet_generate (<args>));
    
 	/* Create a 'demand info packet' . */
	demand_pk = op_pk_create_fmt ("demand_info");
	if (demand_pk == OPC_NIL)
		op_sim_end ("Error from OMS basetraf src process model (oms_basetraf_src):",
		"Unable to create bgutil_tracer packet format.", "","");

	/* Allocate memory for the demand packet info struct. */
	demand_info_ptr = (OmsT_Demand_Packet_Info *) op_prg_mem_alloc (sizeof (OmsT_Demand_Packet_Info)); 
    	
    /* Store the conversation info in the packet. */
	demand_info_ptr->conversation_info_ptr = conversation_ptr;
		
	/* Set the demand_info packet field    */
	op_pk_nfd_set (demand_pk, "demand_info_ptr", demand_info_ptr,  
		op_prg_mem_copy_create, op_prg_mem_free, sizeof (OmsT_Demand_Packet_Info));

	/* Set the source type in the packet */
	if (my_protocol == OmsC_Protocol_IP)
		source_type = OmsC_Source_IP; 
	else if (my_protocol == OmsC_Protocol_ATM)
		source_type = OmsC_Source_ATM;
	else if (my_protocol == OmsC_Protocol_FC)
		source_type = OmsC_Source_FC;
			
	op_pk_nfd_set (demand_pk, "src_type", source_type);


	/* Get the explicit traffic generation parameters. */
	expl_traf_params_ptr = conversation_ptr->explicit_traffic_params_ptr;

	if (expl_traf_params_ptr->avg_pk_size == OMSC_BGUTIL_SEGMENT_ATM)
		packet_size = OMSC_BGUTIL_SEGMENT_ATM;
	else
		{
	    /* Draw a packet size from the distribution. */
	    packet_size = (OpT_Packet_Size) oms_bgutil_pk_size_compute 
			(expl_traf_params_ptr->pk_size_dist_handle);
		}

	/* Get the current simulation time. */
    current_time = op_sim_time ();
	
    /* Set the packet info. */
	demand_info_ptr->pk_size = (double) packet_size;

	/* Cache the stat_info_ptr. */
	stat_info_ptr = conversation_ptr->stat_info_ptr;

	/* Update the traffic sent statistics. */
    if (stat_info_ptr != OPC_NIL)
		{
        OmsT_Bgutil_Routed_State*       sent_bg_state_ptr;

	    /* Get the sent bgutil traffic state. Do not create one if it does not exist. */
  	    sent_bg_state_ptr = oms_bgutil_demand_sent_stat_routed_state_get (OPC_FALSE);

		/* Update bgutil statistics. */
		oms_bgutil_stats_update_for_flow (
			conversation_ptr->demand_objid, 
			&stat_info_ptr->last_sent_stat_update_time,	
	    	sent_bg_state_ptr, OPC_NIL, &stat_info_ptr->traff_sent_pps_hndl, 
			OPC_NIL,  &stat_info_ptr->traff_sent_bps_hndl);
		
		/* Update the last stat write time. */
		stat_info_ptr->last_sent_stat_update_time = current_time;

		op_stat_write (stat_info_ptr->traff_sent_bps_hndl, (double) packet_size);
		op_stat_write (stat_info_ptr->traff_sent_bps_hndl, 0.0);
		op_stat_write (stat_info_ptr->traff_sent_pps_hndl, 1.0);
		op_stat_write (stat_info_ptr->traff_sent_pps_hndl, 0.0);
		}
	
    /* Tag the demand packet as special so that we can find it efficiently*/
	/* in models that need to make use of this traffic information.		  */
	op_pk_encap_flag_set (demand_pk, OMSC_DEMAND_ENCAP_FLAG_INDEX);
	
   	/* Traffic events store addresses as pointers because they handle */
	/* many different types of addresses; cast to our specific form.  */
	if (my_protocol == OmsC_Protocol_IP)
		{
		/* Create an ip3_dgram packet, encapsulate the tracer packet, */
		/* and send it to ip to be routed to the network. 			  */
		ip_basetraf_src_pk_send (OPC_NIL, conversation_ptr, OPC_NIL, 0, demand_pk, packet_size);
		}
	
	else if (my_protocol == OmsC_Protocol_ATM)
		{
		/* Create an ams_tracer_encap packet, encapsulate the tracer */
		/* packets, and send it to ATM to be sent on the network.	*/
		atm_basetraf_src_pk_send (OPC_NIL, conversation_ptr, dest_index,
			demand_pk, packet_size);
		}
	else if (my_protocol == OmsC_Protocol_FC)
		{
		/* Create a new fc_tracer_encap_pkt, encapsulate the tracer pkts */
		/* and send it to FC trans to be sent onto the network		     */
		fc_basetraf_src_pk_send (OPC_NIL, conversation_ptr, dest_index);
		}

    /* Calculate the next packet arrival time. */
    arrival_time =  current_time + (oms_bgutil_ia_time_compute_core 
		(expl_traf_params_ptr->ia_time_dist_handle) / conversation_ptr->explicit_traffic_ratio);
	
	/* Schedule the next packet arrival. */
	if (arrival_time < traf_event_ptr->end_time)
		{
		/* Use negative interrupt code to signify that this is an explicit packet.  */
		/* Destination index is encoded as a negative of the interrupt code shifted */
		/* shifted by one. Destination 0 is encoded as (-1), destination 1 as (-2), */
		/* destination 2 as (-3), etc.                                              */

		op_intrpt_schedule_self (arrival_time, (-dest_index - 1));
		}

    FOUT;
	}


static OmsT_Basetraf_Demand_Stat_Info *
oms_basetraf_demand_stat_info_init (Objid demand_id)
	{
	Stathandle     ete_delay_hndl;        
	Stathandle     jitter_hndl;        
	Stathandle     traff_sent_pps_hndl;        
	Stathandle     traff_sent_bps_hndl;        
	Stathandle     traff_receiv_bps_hndl;        
	Stathandle     traff_receiv_pps_hndl;       
   	
    OmsT_Basetraf_Demand_Stat_Info *  stat_info_ptr = OPC_NIL;
		
	FIN (oms_basetraf_demand_stat_info_init (demand_id));

	/* Sanity check */
	if (demand_id == OPC_OBJID_INVALID)
		{
		FRET (OPC_NIL);
		}


	/* Register all the statistics. */
    ete_delay_hndl        = op_stat_obj_reg ("Packet ETE Delay (sec)", demand_id, OPC_STAT_INDEX_NONE);
    jitter_hndl           = op_stat_obj_reg ("Packet Jitter (sec)", demand_id, OPC_STAT_INDEX_NONE); 
    traff_sent_bps_hndl   = op_stat_obj_reg ("Traffic Sent (bits/sec)", demand_id, OPC_STAT_INDEX_NONE);
    traff_sent_pps_hndl   = op_stat_obj_reg ("Traffic Sent (packets/sec)", demand_id, OPC_STAT_INDEX_NONE);
    traff_receiv_bps_hndl = op_stat_obj_reg ("Traffic Received (bits/sec)", demand_id, OPC_STAT_INDEX_NONE);
    traff_receiv_pps_hndl = op_stat_obj_reg ("Traffic Received (packets/sec)", demand_id, OPC_STAT_INDEX_NONE);
	

	/* Exit if none of the stats is being probed. */
    if ((op_stat_valid (ete_delay_hndl) == OPC_FALSE) && (op_stat_valid (jitter_hndl) == OPC_FALSE) && 
		(op_stat_valid (traff_sent_bps_hndl) == OPC_FALSE) && (op_stat_valid (traff_sent_pps_hndl) == OPC_FALSE) && 
		(op_stat_valid (traff_receiv_bps_hndl) == OPC_FALSE) && (op_stat_valid (traff_receiv_pps_hndl) == OPC_FALSE))  
		FRET (OPC_NIL);
 
    
	/* Allocate memory for the stat info. */
	stat_info_ptr = (OmsT_Basetraf_Demand_Stat_Info *) 
		op_prg_mem_alloc (sizeof (OmsT_Basetraf_Demand_Stat_Info));
	
    /* Store the statistic handles. */
    stat_info_ptr->ete_delay_hndl        = ete_delay_hndl;
    stat_info_ptr->jitter_hndl           = jitter_hndl;
    stat_info_ptr->traff_sent_bps_hndl   = traff_sent_bps_hndl;
    stat_info_ptr->traff_sent_pps_hndl   = traff_sent_pps_hndl;
    stat_info_ptr->traff_receiv_bps_hndl = traff_receiv_bps_hndl;
    stat_info_ptr->traff_receiv_pps_hndl = traff_receiv_pps_hndl;

	/* Initialize the values. */   
    stat_info_ptr->last_delay_value = -1.0;
	stat_info_ptr->last_sent_stat_update_time = 0.0;
	stat_info_ptr->last_received_stat_update_time = 0.0;

	FRET (stat_info_ptr);
	}


static Boolean
oms_basetraf_rr_info_request (IpT_Conversation_Info* conversation_ptr)
	{
	Boolean			record_route_info = OPC_FALSE;
	
	/** Depending upon the mode in which data needs to be recorded	**/
	/** return a TRUE or FALSE indicating whether the calling		**/
	/** function needs to request route-recording option or not.	**/
	FIN (oms_basetraf_rr_info_request (conversation_ptr, traf_event_ptr));
	
	
	/* Check for the most basic case when this has been disabled	*/
	/* for this conversation pair entry.							*/
	switch (conversation_ptr->route_record_option)
		{
		case OmsC_Tracer_RR_Disabled: 		record_route_info = OPC_FALSE; 	break;
		
		case OmsC_Tracer_RR_All_Packets:	record_route_info = OPC_TRUE; 	break;
		
		case OmsC_Tracer_RR_One_Per_Flow:
			{
			/* Only one packet per flow should be tagged for route	*/
			/* recording.											*/
			if (conversation_ptr->route_recorded == OPC_FALSE)
				{
				/* Return a positive decision.	*/
				record_route_info = OPC_TRUE;
				
				/* Disable subsequent recording of data.	*/
				conversation_ptr->route_recorded = OPC_TRUE;
				}
			
			break;
			}

		default:	record_route_info = OPC_FALSE; 	break;
		}	

	FRET (record_route_info);
	}

static void
oms_basetraf_src_error (const char* msg)
	{
	/** Print an error message and exit the simulation. **/
	FIN (oms_basetraf_src_error (msg));

	op_sim_end ("Error from OMS basetraf src process model (oms_basetraf_src):",
				msg, OPC_NIL, OPC_NIL);
	
	FOUT;
	}

static void
ip_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr, 
	OmsT_Bgutil_Tracer_Packet_Info* trc_pkt_info_ptr, int conn_class, Packet * demand_pkptr,
	OpT_Packet_Size packet_size)
	{
	Packet*	 			ip_pkptr = OPC_NIL;
	IpT_Dgram_Fields*	ip_dgram_fd_ptr = OPC_NIL;
	Packet*				outgoing_pkptr;

	IpT_Conversation_Info* 		ip_conv_info_ptr = OPC_NIL; 
	char						src_name  [OMSC_HNAME_MAX_LEN];
	char						dest_name [OMSC_HNAME_MAX_LEN];
	static int					bgutil_tracer_pkt_seq = 0;
	IpT_Tracer_Pkt_IP_Info* 	ip_info_ptr = OPC_NIL;
	double						ip_overhead;
	int							vrf_index, intf_index;

	
	/* static file handle, so that the call to obtain 	*/
	/* the file handle is called only once				*/
	static OmsT_Ext_File_Handle	rte_file_hndl = OPC_NIL;
		
	/* Create an IP packet and encapsulate the new tracer pk	*/
	/* within its data field. The data field has a modeled size	*/
	/* of zero in order to allow breaking of the packet into	*/
	/* pre-determined arbitrarily small sizes. The bulk size	*/
	/* attribute of the IP packet will instead be used to model	*/
	/* the size of the encapsulated data.						*/
	FIN (ip_basetraf_src_pk_send (tracer_pkptr, dest_addr, conn_class));

	/* Cache the packet that must be processed. Note that when	*/
	/* we are sending dest to src tracer packet, both tracer	*/
	/* and demand packets are NIL.								*/
	outgoing_pkptr = (tracer_pkptr != OPC_NIL) ? tracer_pkptr : demand_pkptr;

	ip_pkptr = op_pk_create_fmt ("ip_dgram_v4");
	if (ip_pkptr == OPC_NIL)
		oms_basetraf_src_error ("Unable to create IP datagram.");

	/* Recasting IP-specific information */
	ip_conv_info_ptr = (IpT_Conversation_Info*) conversation_ptr->protocol_info; 

	/* Check whether this is a traffic-loaded LSP. */
	if (ip_conv_info_ptr->protocol	== OmsC_Protocol_MPLS)
		{
		/* Set the source type on the tracer packet to MPLS. */
		op_pk_nfd_set(tracer_pkptr, "src_type", OmsC_Source_MPLS);
		}
	
	if (ip_conv_info_ptr)
		{
		/* Route record may be requested by both tracer packets and explicit	*/
		/* demand packets, but not by dest to source packets.					*/
		if ((outgoing_pkptr != OPC_NIL) && (oms_basetraf_rr_info_request (ip_conv_info_ptr) == OPC_TRUE))
			{
			if (rte_file_hndl == OPC_NIL)
				{
				/* Obtain a file handle	of the <prj-sce>_conv_flow_routes.gdf file	*/
				rte_file_hndl = Oms_Ext_File_Handle_Get (
					OMSC_EXT_FILE_PROJ_SCEN_NAME, "conv_flow_routes", OMSC_EXT_FILE_GDF);
				}

			/* Add information about the flow itself:				*/
			/*  1. Source name										*/
			/*  2. Destination name									*/
			/*	3. Time at which this tracer is being generated.	*/
			/*  4. A unique generation index.						*/
			/*  5. The name of the demand.							*/
			oms_tan_hname_get (op_topo_parent (my_id), src_name);
			
			if (conversation_ptr->dest_objid != OMSC_BASETRAF_MCAST_DEST_OBJID)
				{	
				/* This is an IP demand.	*/
				oms_tan_hname_get (conversation_ptr->dest_objid, dest_name);
				}
			else
				{
				/* This is an IP Multicast demand.	*/
				ip_address_print (dest_name, inet_ipv4_address_get (ip_conv_info_ptr->actual_dest_addr));
				}
			
			oms_rr_pkt_info_init (outgoing_pkptr, src_name, dest_name, op_sim_time (), bgutil_tracer_pkt_seq++, 
				ip_conv_info_ptr->demand_name, rte_file_hndl);
			
			}
		
		if (outgoing_pkptr != OPC_NIL)
			{
			/* Socket information will be present in both explicit and tracer packets.	*/
			/* So IP information must be created if either one of them is being sent.	*/
			
			/* Also get the Ip Info and store the info inTracer packet		*/
			ip_info_ptr = (IpT_Tracer_Pkt_IP_Info*) op_prg_mem_alloc (sizeof (IpT_Tracer_Pkt_IP_Info));

			/* Make sure that the addresses are valid						*/
			if (inet_address_valid (ip_conv_info_ptr->actual_src_addr))
				ip_info_ptr->actual_src_addr = inet_address_copy (ip_conv_info_ptr->actual_src_addr);
			else
				ip_info_ptr->actual_src_addr = inet_address_copy (ip_conv_info_ptr->src_addr);

			if (inet_address_valid (ip_conv_info_ptr->actual_dest_addr))
				ip_info_ptr->actual_dest_addr = inet_address_copy (ip_conv_info_ptr->actual_dest_addr);
			else
				ip_info_ptr->actual_dest_addr = inet_address_copy (ip_conv_info_ptr->dest_addr);

			ip_info_ptr->src_port = ip_conv_info_ptr->src_port;
			ip_info_ptr->dest_port = ip_conv_info_ptr->dest_port;
			ip_info_ptr->protocol = ip_conv_info_ptr->protocol;
				
			/* Set the socket information in the appropriate packet.	*/
			op_pk_nfd_set (outgoing_pkptr, "ip_info_ptr", ip_info_ptr,  
							ip_support_tracer_pk_info_copy_proc, ip_support_tracer_pk_info_dealloc_proc, 0);
			}

		}

	/* Encapsulate the tracer packet into IP Dgram packet					*/	
	if (tracer_pkptr != OPC_NIL)
		{
		if (op_pk_nfd_set (ip_pkptr, "data", tracer_pkptr) == OPC_COMPCODE_FAILURE)
			oms_basetraf_src_error ("Unable to set data in IP datagram.");
		}

	/* Encapsulate the demand packet into IP Dgram packet					*/	
	if (demand_pkptr != OPC_NIL)
		{
		/* Adjust the packet size based on the header modeling approach. */
		if (conversation_ptr->start_overhead_at_layer < 3 )
			{
			ip_overhead = (inet_address_family_get (&(ip_conv_info_ptr->dest_addr)) == InetC_Addr_Family_v4) ?
				IPC_DGRAM_HEADER_LEN_BITS : IPV6C_DGRAM_HEADER_LEN_BITS;
	       	packet_size = packet_size - ip_overhead;

			if (packet_size < 0)
				packet_size = 0;
			}
		
		op_pk_total_size_set (demand_pkptr, packet_size);

		if (op_pk_nfd_set (ip_pkptr, "data", demand_pkptr) == OPC_COMPCODE_FAILURE)
			oms_basetraf_src_error ("Unable to set data in IP datagram.");

		op_pk_bulk_size_set (ip_pkptr, packet_size);
		}
    else
		{
		/* Set the bulk size of the IP packet to model the space	*/
		/* occupied by the encapsulated data.						*/
	 	op_pk_bulk_size_set (ip_pkptr, 0);
		}
	
	/* No request should be made to ip3_rte, so explicitly de-install any outstanding ICIs. */
	op_ici_install (OPC_NIL);
	
	/* Use multicast major port to inform IP RTE process that this demand 	*/
	/* is sourced on this router. It will then send the packet to PIM-SM	*/
	/* rather than to an outgoing interface.								*/
	/* It will then be reset to the original value.							*/
	if ((trc_pkt_info_ptr != OPC_NIL) && (trc_pkt_info_ptr->dest_objid == OMSC_BASETRAF_MCAST_DEST_OBJID))
		{
		/* Set the port to an invalid index.	*/
		ip_ptc_mem_ptr->ip_mcast_ptc_info.major_port = IPC_MCAST_MAJOR_PORT_INVALID;
		}

	/*	Create fields data structure that contains orig_len, 	*/
	/*	ident, frag_len, ttl, src_addr, dest_addr, frag, 		*/
	/*	connection class, src and dest internal addresses.		*/
	ip_dgram_fd_ptr = ip_dgram_fdstruct_create ();
	
	/* Assign a source address only if a valid */
	/* one is specified in the demand attribute*/
	if (inet_address_valid (ip_conv_info_ptr->src_addr))
		{
		ip_dgram_fd_ptr->src_addr       = inet_address_copy (ip_conv_info_ptr->src_addr); 
		ip_dgram_fd_ptr->src_internal_addr = inet_rtab_addr_convert (ip_conv_info_ptr->src_addr);
		}

	/* No need to check the validity of dest_addr   */
	/* since no traffic events will be created if   */
	/* the demand's destination is not successfully */
	/* set. */
	ip_dgram_fd_ptr->dest_addr			= inet_address_copy (ip_conv_info_ptr->dest_addr);
	ip_dgram_fd_ptr->dest_internal_addr = inet_rtab_addr_convert (ip_conv_info_ptr->dest_addr);
	ip_dgram_fd_ptr->connection_class	= conn_class;

	/* Set the correct protocol in the IP datagram.                 */
	ip_dgram_fd_ptr->protocol 			= IpC_Protocol_Basetraf;

	if (demand_pkptr != OPC_NIL)
		{
		ip_dgram_fd_ptr->frag_len	= packet_size/8;
		ip_dgram_fd_ptr->orig_len	= packet_size/8;
		ip_dgram_fd_ptr->ident		= 0;
		}
	else
		{
		/* Set the length attributes of the IP packet.				*/
		ip_dgram_fd_ptr->orig_len	= 0;
		ip_dgram_fd_ptr->frag_len	= 0;
		ip_dgram_fd_ptr->ident		= -1;
		}
		
	/* Indicate that the packet is not yet fragmented.			*/
	ip_dgram_fd_ptr->frag				= 0;

	/* Just setting ToS and Traffic Class for now	*/
	if (ip_conv_info_ptr)
		{
		ip_dgram_fd_ptr->tos			= ip_conv_info_ptr->bgutil_tos;
		ip_dgram_fd_ptr->traffic_class	= ip_conv_info_ptr->traffic_class; 
		}
	
	/* Also set the compression method and original size (only the size of  */
	/* IP datagram header in this case) fields.								*/
	ip_dgram_fd_ptr->compression_method = IpC_No_Compression;
	ip_dgram_fd_ptr->original_size      = 160;

	/*	Set the fields structure inside the ip datagram.		*/
	op_pk_nfd_set (ip_pkptr, "fields", ip_dgram_fd_ptr, ip_dgram_fdstruct_copy,
		ip_dgram_fdstruct_destroy, sizeof(IpT_Dgram_Fields));

	/* If the source interface is set, then the interface may belong to a VRF.	*/
	/* The VRF index must be indicated on the packet so that IP knows which		*/
	/* table to use to forward the packet.										*/
	if (inet_address_valid (ip_dgram_fd_ptr->src_addr))
		{
		if (iprmd_ptr == OPC_NIL)
			iprmd_ptr = ip_support_module_data_get (op_topo_parent (op_id_self ()));
		
		if (ip_node_is_pe (iprmd_ptr) && inet_rte_is_local_address (ip_dgram_fd_ptr->src_addr, iprmd_ptr, &intf_index))
				{
				vrf_index = ip_vrf_index_for_intf_index_get (iprmd_ptr, intf_index);
				if (vrf_index != IPC_VRF_INDEX_NONE)
					op_pk_fd_set_int32 (ip_pkptr, IPC_DGRAM_FD_INDEX_VRF_INDEX, vrf_index, 0);
				}
		}
	
	/* Prepare to send the packet to ip, where it will get sent to the 		*/
	/* network. Install the ip3_dgram_pkptr in the memory we are sharing 	*/
	/* with our parent process model. 										*/
	ip_ptc_mem_ptr->child_pkptr = ip_pkptr;
	ip_ptc_mem_ptr->child_process_id = my_process_id;

	/* Invoke our parent process model, which will route the ip3_dgram 	*/
	/* packet containing the tracer packet to the destination address.	*/
	/* This is the last action for oms_basetraf_src this event.			*/
	op_pro_invoke (parent_prohandle, OPC_NIL);
	
	FOUT;
	}

static void
atm_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr, 
    int dest_index, Packet * demand_pkptr, OpT_Packet_Size packet_size)
	{
	Packet*				encap_pkptr;
	AtmT_Conversation_Info* atm_conv_info_ptr = OPC_NIL; 
	int dest_atm_addr; 
	
	FIN (atm_basetraf_src_pk_send (tracer_pkptr, dest_atm_addr, dest_index));
	
	/* recover the ATM-specific information from the        */
	/* conversation index. A pointer to this information    */
	/* will be sent to the parent as op_pro_invoke() memory.*/
	if (conversation_ptr)
		{
		atm_conv_info_ptr = (AtmT_Conversation_Info*) conversation_ptr->protocol_info; 
		
		dest_atm_addr = atm_conv_info_ptr->dest_addr; 
		}
		
	/* Create an "ams_tracer_encap" packet and encapsulate the	*/
	/* new tracer pk within it. The data field has a modeled 	*/
	/* size of zero in order to allow breaking of the packet 	*/
	/* into pre-determined arbitrarily small sizes.				*/
	encap_pkptr = op_pk_create_fmt ("ams_tracer_encap");
	if (encap_pkptr == OPC_NIL)
		oms_basetraf_src_error ("Unable to create tracer packet encapsulator packet for ATM.");
	
	/* Set fields inside encapsualtor packet.		*/
	op_pk_nfd_set (encap_pkptr, "dest atm addr", dest_atm_addr);
	if (tracer_pkptr != OPC_NIL)
		{
		if (op_pk_nfd_set (encap_pkptr, "tracer packet", tracer_pkptr) == OPC_COMPCODE_FAILURE)
			{
			oms_basetraf_src_error ("Unable to encapsulate tracer packet.");
			}
		}
	else if (demand_pkptr != OPC_NIL)	
		{
		if (op_pk_nfd_set (encap_pkptr, "tracer packet", demand_pkptr) == OPC_COMPCODE_FAILURE)
			{
			oms_basetraf_src_error ("Unable to encapsulate demand packet.");
			}
	
		/* Adjust the packet size based on the overhead modeling method. */
        if (conversation_ptr->model_atm_overhead == OPC_FALSE)
			{
			if (atm_conv_info_ptr != OPC_NIL)
				{
				if (atm_conv_info_ptr->aal_type == 5)
					{
					/* AAL5 */
					packet_size = packet_size - OMSC_BGUTIL_OVERHEAD_ATM - 64;
					}
				else
					{
					/* AAL2 */
					packet_size = packet_size - OMSC_BGUTIL_OVERHEAD_ATM - 32;
					}
				}
			else
				{
				/* Assume AAL5 */
	            packet_size = packet_size - OMSC_BGUTIL_OVERHEAD_ATM - 64;
				}
			}	
		
		op_pk_bulk_size_set (encap_pkptr, packet_size);
		}
	else
		{
		/* Since ATM does not multiplex higher layer protocols over a 	 */
		/* single connection, the encap_flag must be used to distinguish */
		/* all basetraf packets, even those for dest-to-src events.		 */


		if (demand_pkptr != OPC_NIL)
			{
			/* Mark the packet as carrying a demand packet. */
			op_pk_encap_flag_set (encap_pkptr, OMSC_DEMAND_ENCAP_FLAG_INDEX);
			}
	    else	
			{
			/* Mark the packet as carrying a bgutil tracer packet. */
			op_pk_encap_flag_set (encap_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX);
			}
		
		/* ATM models do not use the oms_rr package to record PVC routes.*/
		/* Hence we need not set OMSC_RR_ENCAP_FLAG_INDEX here.			 */
		}

	/* Set the fields in the parent-to-child memory	*/
	atm_ptc_mem_ptr->encap_pkptr = encap_pkptr;
	atm_ptc_mem_ptr->pk_dest_atm_addr = dest_atm_addr;
	atm_ptc_mem_ptr->pk_agenda_conv_index = dest_index;
	
	/* Invoke our parent process model, which will deliver the encap_packet */
	/* containing the tracer packet to the call control process in this .	*/
	/* module. This is the last action for oms_basetraf_src this event.		*/
	op_pro_invoke (parent_prohandle, atm_conv_info_ptr);
	
	FOUT;
	}

static void
fc_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr, 
    int dest_index)
	{
	Packet*					encap_pkptr;
	FcT_Conversation_Info* 	fc_conv_info_ptr = OPC_NIL; 
	
	/** Recover the Fc-specific information from the         **/
	/** conversation index. A pointer to this information    **/
	/** will be sent to the parent as op_pro_invoke() memory.**/
	FIN (fc_basetraf_src_pk_send (tracer_pkptr, dest_atm_addr, dest_index));
	
	if (conversation_ptr)
		{
		fc_conv_info_ptr = (FcT_Conversation_Info*) conversation_ptr->protocol_info; 
		}
		
	/* Create an "fc_tracer_encap" packet and encapsulate the	*/
	/* new tracer pk within it. The data field has a modeled 	*/
	/* size of zero in order to allow breaking of the packet 	*/
	/* into pre-determined arbitrarily small sizes.				*/
	
	encap_pkptr = op_pk_create_fmt ("fc_tracer_encap");
	if (encap_pkptr == OPC_NIL)
		oms_basetraf_src_error ("Unable to create tracer packet encapsulator packet for FC.");
	
	/* Set fields inside encapsualtor packet.		*/
	op_pk_nfd_set (encap_pkptr, "dest fc addr", *(fc_conv_info_ptr->dest_addr_ptr));
	if (tracer_pkptr != OPC_NIL)
		{
		if (op_pk_nfd_set (encap_pkptr, "tracer packet", tracer_pkptr) == OPC_COMPCODE_FAILURE)
			{
			oms_basetraf_src_error ("Unable to encapsulate tracer packet.");
			}
		}

	/* Set the fields in the parent-to-child memory	*/
	fc_ptc_mem_ptr->encap_pkptr = encap_pkptr;
	fc_ptc_mem_ptr->pk_dest_fc_addr_ptr = fc_conv_info_ptr->dest_addr_ptr;	
	fc_ptc_mem_ptr->pk_agenda_conv_index = dest_index;
	fc_ptc_mem_ptr->qos_class = fc_conv_info_ptr->qos_class;
	fc_ptc_mem_ptr->pk_dest_tpal_addr = fc_conv_info_ptr->dest_tpal_addr;
	
	/* Invoke our parent process model to send this pkt onto the network	*/
	op_pro_invoke (parent_prohandle, fc_ptc_mem_ptr);
	
	FOUT;
	}

static void
fr_basetraf_src_pk_send (Packet* tracer_pkptr, OmsT_Basetraf_Conversation_Info* conversation_ptr) 
	{
	FrT_Basetraf_Ptc_Mem_Basetraf   fr_ptc_mem;
	
    /** Recover the frame relay specific information from the **/
	/** conversation index. A pointer to this information     **/
	/** will be sent to the parent as op_pro_invoke() memory. **/
	FIN (fr_basetraf_src_pk_send (tracer_pkptr, conversation_ptr));
	
    /* Sanity checks. */
	if (tracer_pkptr == OPC_NIL)
		FOUT;
	
	if (conversation_ptr == OPC_NIL)
		{
		op_pk_destroy (tracer_pkptr);
		FOUT;
		}

     /* Set the bulk size of the tracer packet to zero. */
	 op_pk_total_size_set (tracer_pkptr, 0);

	/* Set the fields in the parent-to-child memory.	*/
	fr_ptc_mem.child_pkptr = tracer_pkptr;
	fr_ptc_mem.vc_objid    = conversation_ptr->demand_objid;

	/* The connection pointer is populated by the parent process during the first  */
	/* invocation. The pointer will be stored in the protocol_info and reused for  */
	/* all the subsequent packets from this conversation.                          */	
	fr_ptc_mem.conn_pptr    = (FrT_Frad_Conn_Desc**) &conversation_ptr->protocol_info; 
		
	/* Invoke parent process model to send this pkt onto the network	*/
	op_pro_invoke (parent_prohandle, &fr_ptc_mem);

	FOUT;
	}

static Compcode
oms_basetraf_node_addr_get (Objid node_objid, OmsT_Protocol protocol, void* addr_ptr)
	{
	List				proc_rechandle_list;
	OmsT_Pr_Handle		proc_rechandle;
	Compcode			status = OPC_COMPCODE_SUCCESS;
	int					atm_addr;
	int*				atm_addr_ptr;
	char				protocol_name [10];
	
	/** Based on the specified protocol, determine the address as	**/
	/** published in process registry.								**/
	FIN (oms_basetraf_node_addr_get (node_objid, protocol));

	switch (protocol)
		{
		case OmsC_Protocol_ATM:
			{
			/* Initialize the correct address pointer and protocol string.	*/
			atm_addr_ptr = (int*) addr_ptr;
			strcpy (protocol_name, AMSC_MOD_PROTO_ATM_LAYER);
			break;
			}
		
		default:
			{
			/* Unknown protocol, so just return here.	*/
			/* *addr_ptr will not be valid in this case	*/
			FRET (OPC_COMPCODE_FAILURE);
			}
		}

  if (protocol == OmsC_Protocol_ATM)
		{
		/* Use the process registry to get all process handles	*/
		/* from the specified node that have a "protocol" attr	*/
		/* equal to protocol_name.								*/
		oms_pr_process_discover (OPC_OBJID_INVALID, &proc_rechandle_list,
			"node objid",	OMSC_PR_OBJID,		node_objid,
			"protocol",		OMSC_PR_STRING,		protocol_name,
			OPC_NIL);

		/* Get the address attr from the 0-th (only) rechandle.	There may be 	*/
		/* more than one record if there are several IP/ATM/etc. modules in the */
		/* node, but this is unlilely. Even if it did happen, we would just 	*/
		/* ignore the other IP/ATM/etc. modules. 								*/
		proc_rechandle = (OmsT_Pr_Handle) op_prg_list_access (&proc_rechandle_list, 0);
		
		if (oms_pr_attr_get (proc_rechandle, "atm_address", OMSC_PR_INT32, &atm_addr) == OPC_COMPCODE_FAILURE)
			{
			status = OPC_COMPCODE_FAILURE;
			}
		else
			{
			/* Set the address information that we will return to the			*/
			/* discovered ATM address.											*/
			*atm_addr_ptr = atm_addr;
			}
		
		/* Clean up. */
		while (op_prg_list_size (&proc_rechandle_list) > 0)
			op_prg_list_remove (&proc_rechandle_list, OPC_LISTPOS_HEAD);		
		}
		
	/* Return status.	*/
	FRET (status);
	}

static int
oms_basetraf_event_qsort (const void * a, const void * b)
	{
	OmsT_Basetraf_Event	* ea = *(OmsT_Basetraf_Event **) a;
	OmsT_Basetraf_Event	* eb = *(OmsT_Basetraf_Event **) b;
	double				dt = ea->start_time - eb->start_time;
	
	// basetraf event start_time order proc for qsort
	if (dt < 0)
		return -1;
	else if (dt > 0)
		return 1;

	return 0;
	}

static OmsT_Basetraf_Agenda
oms_basetraf_agenda_build (Objid module_objid, OmsT_Protocol protocol, 
    double initial_offset, double max_dispersal_offset, double scaling_factor)
    {
    char							my_hname [OMSC_HNAME_MAX_LEN];
    char							dest_hname [OMSC_HNAME_MAX_LEN];
    char							src_hname [OMSC_HNAME_MAX_LEN];
	OmsT_Traffic_Demand_Info*		traffic_demand_info_ptr; 
	Objid							demand_objid; 	
    int								num_in_demands;
	int								num_out_demands;
    List							incoming_demands_list;
	List							outgoing_demands_list; 
    int								i, j;
	Boolean							dest_set = OPC_FALSE;
	
    Prg_List						traf_event_list;
	OmsT_Basetraf_Event*            per_demand_event_list; 
	double							per_demand_start_time = 0.0;
	double							per_demand_duration; 
    int							    traf_header_num_intervals;
	
	Objid							src_objid, dest_objid;
    double							src_max_dispersal_offset;
    char							msg0[512];
    char							msg1[512];
    int								trace_active = OPC_FALSE;
	Objid							node_objid;
	
	PrgT_Profile_Handle				pps_profile_hndl; 
	PrgT_Profile_Handle				bps_profile_hndl;
	double						    growth_factor = 1.0; 
	
    static double					omsi_basetraf_sim_duration = -1.0;
    static int 						omsi_basetraf_cmo_defined = OPC_FALSE;
    static Cmohandle 				omsi_basetraf_cmo_h;

	Objid							bgutil_specs_objid, cmpd_objid; 
	char							stat_annotate_string [2*OMSC_HNAME_MAX_LEN + 15];
	char							pkt_size_pdf_str[256];
	char							pkt_iatime_pdf_str[256]; 

    OmsT_Basetraf_Agenda			agenda;
    OmsT_Basetraf_Event*			traf_event_ptr;
	OmsT_Basetraf_Conversation_Info *conversation_ptr;	
	OmsT_Bgutil_Traf_Config_Info*	default_traf_info_ptr;
	
    /* Builds an 'agenda' for a given node of all of the traffic that		*/
    /* needs to be generated by that node towards others. An agenda 		*/
    /* is essentially a time ordered list of traffic changes. 				*/
    /* Traffic is provided for the specified protocol and destination		*/
    /* addresses are in terms understood by that protocol. 					*/

    /* In addition to specifing the traffic changes for all destinations	*/
    /* of this node, the agenda starts with traffic to each of this node's	*/
    /* sources of traffic.  (This means that each destination will send		*/
    /* packets before any sources attempt to send traffic.  This is done	*/
    /* because some routing nodes will broadcast traffic to a silent 		*/
    /* destination). 														*/

    /* initial_offset (sec) specifies a delay for first and all subsequent  */
    /* traf_events in the agenda.  (e.g. for IP traffic, you might have to  */
    /* wait for RIP to stabilize before attempting to send any bastraf		*/
    /* related traffic).  max_dispersal_offset (sec) is the upper limit for */
    /* an additional "wiggle" delay to spread the start of traf_events.		*/

    /* The final agenda will offset events: 			 		*/
    /* 	destination to source events in the range:				*/
    /* 		time = initial_offset								*/
    /* 		to													*/
    /*		time = initial_offest + (max_dispersal_offset/2)	*/
    /*  source to destination events in the range:				*/
    /*      time = initial_offset + max_dispersal_offset		*/
    /* 		to													*/
    /*		time = initial_offset + 2 * max_dispersal_offset	*/
    FIN (oms_basetraf_agenda_build (module_objid, protocol, ...));
	
	/* Obtain the node objid */
	node_objid = op_topo_parent (module_objid);
	
    /* Start by initializing the local agenda to an empty agenda. */
    agenda.event_count = 0;
    agenda.event_ptr_array = OPC_NIL;
    agenda.conversation_info_array = OPC_NIL;
    agenda.num_conversations = 0; 
	
    /* Initialize the event index to -1, meaning we haven't started yet. 	*/
    /* This is incremented when the first event is scheduled.		*/
    agenda.event_index = -1;
		
    /* Determine simulation duration. We use this in conjuction with the 2 */
	/* per-demand attributes "Traffic Start Time" and "Traffic Duration" to*/
	/* limit the amount of traffic event data that we need to read.		   */
    if (omsi_basetraf_sim_duration == -1.0)
		{
		omsi_basetraf_sim_duration = 1000.0;
		if (op_ima_sim_attr_exists ("duration") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "duration", &omsi_basetraf_sim_duration);
			}
		}

    if (omsi_basetraf_cmo_defined == OPC_FALSE)
		{
		omsi_basetraf_cmo_h = prg_cmo_define ("oms_basetraf_ev");
		omsi_basetraf_cmo_defined = OPC_TRUE;
		}

    /* Obtain a hierarchical name for the node in which this process resides. */
    oms_tan_hname_get (op_topo_parent (op_id_self ()), my_hname);

    if (op_prg_odb_ltrace_active ("basetraf"))
		{
		trace_active = OPC_TRUE;
		sprintf (msg0, "Source node (%s) building a basetraf agenda.", my_hname);
		op_prg_odb_print_major (msg0, OPC_NIL);
		}

	/* Make a list of demands pointing out of this node                    */
	/* Only demands whose 'technology' field matches the protocol included.*/
	op_prg_list_init(&outgoing_demands_list);
	oms_basetraf_demand_dest_list_get (node_objid, protocol, &outgoing_demands_list, 
		omsi_basetraf_sim_duration);
	
	/* Retain the number of outgoing demands */
	num_out_demands = op_prg_list_size(&outgoing_demands_list);
  
	/* Make a list of demands pointing into this node                      */
	/* Only demands whose 'technology' field matches the protocol included.*/
	op_prg_list_init(&incoming_demands_list);	
	oms_basetraf_demand_src_list_get (node_objid, protocol, &incoming_demands_list,
		omsi_basetraf_sim_duration);
	
	/* Retain the number of incoming demands */
	num_in_demands = op_prg_list_size (&incoming_demands_list);
	
    if (num_out_demands == 0 && num_in_demands == 0)
		{
		/* In either case, we do not have any traffic emanating */
		/* from this node.  Return the empty agenda.			*/
		
		if (trace_active == OPC_TRUE)
			{
			op_prg_odb_print_minor ("No demands to process in this node.", OPC_NIL);
			}

		FRET (agenda);
		}
	
	/* Since there are at least one demand having bgutil traffic */
	/* defined as part of its attributes, the flag controlling   */
	/* allocation of bgutil routed states needs to be turned on. */
	oms_basetraf_set_bgutil (); 
 
    /* For this location, build a table of incoming and outgoing */
	/* demands and corresponding traffic for each demand.        */
	
    /* Initialize a list of traffic events. */
    prg_list_init (&traf_event_list);
	
    /* For each demand which has this location as a source, we will 	     */
	/* maintain info specific to that demand, including destination 	     */
	/* objid, destination address, and some sense of the variation in the 	 */
	/* packet size and interarrival times.  We will compute the standard     */
	/* devation of the packet size of each interval for this conversation    */
    /* pair.  First, allocate an array which will contain the conversation 	 */
	/* info.																 */
    agenda.conversation_info_array = (OmsT_Basetraf_Conversation_Info *) 
		op_prg_mem_alloc ((num_out_demands + num_in_demands) *
			sizeof (OmsT_Basetraf_Conversation_Info));

    /* Certain routing nodes (e.g., bridges) will broadcast 			*/
    /* packets addressed to nodes which have been silent for the entire */ 
    /* simulation. To avoid having basetraf traffic broadcasted, we 	*/
    /* will have every basetraf destination send a packet to each of	*/
    /* its sources.  To do this, we add a single basetraf event to the	*/
    /* traffic event list for every incoming demand.                	*/
    for (i = 0; i < num_in_demands; i++)
		{
		/* Initialize all loop variables */
		dest_set = OPC_FALSE;
		
		/* Use the list of demands converging into this node. */
		/* Extract a demand from the list. 					  */
		traffic_demand_info_ptr = (OmsT_Traffic_Demand_Info*)
			op_prg_list_remove (&incoming_demands_list, OPC_LISTPOS_HEAD); 
		
		/* Get the demand's object id - nothing else is needed */
		/* for generating the dest -> src traffic events.      */
		demand_objid = traffic_demand_info_ptr->dmnd_objid; 
		
		/* Get the time the bgutil flow in this demand       */
		/* is to start - this per-demand bgutil start        */
		/* time defaults to simulation attribute "Background */
		/* Traffic Start Delay" (read in initial_offset)     */
		per_demand_start_time = traffic_demand_info_ptr->demand_start_time;  
		
		if (per_demand_start_time == DEFAULT_TRAFFIC_START_TIME)
			per_demand_start_time = initial_offset;  
		
		/* We do not want these packets to queue, so have some spread,	*/
		/* but guarantee we send packets to all sources before we send	*/
		/* packets from the sources.					                */
		src_max_dispersal_offset = 0.5 * max_dispersal_offset;
		per_demand_start_time += op_dist_uniform(src_max_dispersal_offset); 
			   
		/* Do not let this demand's background traffic start beyond end of sim */
		if (per_demand_start_time > omsi_basetraf_sim_duration)
			per_demand_start_time = omsi_basetraf_sim_duration; 

		/* Get the source that originated this incoming demand  */
		src_objid = traffic_demand_info_ptr->far_end_objid; 

		/* Obtain a hierarchical name for this src */
		oms_tan_hname_get(src_objid, src_hname);
		
		/* Get the traffic characteristics for ATM         */
		/* An initial dest->src ATM packet cannot find     */
		/* its VC without 'aal type' and 'qos class' info  */
		if (op_ima_obj_attr_exists (demand_objid, "Traffic Characteristics"))
			{
			op_ima_obj_attr_get (demand_objid, "Traffic Characteristics", &cmpd_objid);
			bgutil_specs_objid = op_topo_child (cmpd_objid, OPC_OBJTYPE_GENERIC, 0);
			}
		else
			{
			bgutil_specs_objid = OPC_OBJID_INVALID; 
			}

	    /* Need to initialize the correct protocol info for ATM */
		/* (i.e. qos class and aal type), because without this  */
		/* protocol info, ATM cannot find the appropriate VC to */
		/* send this initial dest-src packet. 					*/

		conversation_ptr = &(agenda.conversation_info_array[i]);

		/* Save the demand objid in the conversation. This is 	*/
		/* required for incoming demands also because the src	*/
		/* and dest addresses will be read and resolved by this	*/
		/* node (at the time of sending the reverse tracer pkt.	*/
		conversation_ptr->demand_objid = demand_objid;

		if (protocol == OmsC_Protocol_IP)
			{
			/* parse and set the IP-specific attributes        */
			/* in the protocol info field of the conversation. */
			dest_set = ip_basetraf_protocol_parse (&conversation_ptr->protocol_info, 
				my_hname, src_hname, stat_annotate_string, bgutil_specs_objid, 
				demand_objid, src_objid, OPC_FALSE /*is_not_src_to_dest_traffic*/, OPC_FALSE); 		
			}
		else if (protocol == OmsC_Protocol_ATM)
			{
			/* parse and set the ATM-specific attributes       */
			/* in the protocol info field of the conversation. */
			dest_set = atm_basetraf_protocol_parse (&conversation_ptr->protocol_info, src_objid, 
				bgutil_specs_objid, demand_objid, 
				traffic_demand_info_ptr->is_traffic_from_vc);
			}
		else if (protocol == OmsC_Protocol_FC)
			{
			/* parse the FC specific attributes                */
			/* in the protocol info field of the conversation  */
			dest_set = fc_basetraf_protocol_parse (&conversation_ptr->protocol_info, src_objid, 
				bgutil_specs_objid, demand_objid);			
			}
	
		
		/* by now, all necessary attributes are read for this demand */
		/* we can free its pointer */
		op_prg_mem_free (traffic_demand_info_ptr);
		
		if (dest_set)
			{
			conversation_ptr->dest_objid = src_objid;
						
			/* Create a traffic event object for this change in the traffic sequence. 	*/
			traf_event_ptr = (OmsT_Basetraf_Event*) 
				prg_cmo_alloc (omsi_basetraf_cmo_h, sizeof(OmsT_Basetraf_Event));
			
			/* Fill in needed information in the event. */
			traf_event_ptr->conversation_index = i;
			traf_event_ptr->start_time = per_demand_start_time;
			traf_event_ptr->end_time = OMSC_BASETRAF_DEST_TO_SRC_EVENT;
			traf_event_ptr->bits_per_sec = 0.0;
			traf_event_ptr->packets_per_sec = 0.0;
			
			/* Add this traffic event to the list. 			*/
			/* Again, this list contains events for all destinations	*/
			prg_list_insert (&traf_event_list, traf_event_ptr, 0);
			
			if (trace_active == OPC_TRUE)
				{
				/* We are tracing, so print out all events as they are added to */
				/* the event list.						*/
				sprintf (msg0, "==> To source (%s)", src_hname); 
				sprintf (msg1, "    At time (%f)", per_demand_start_time);
				op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
				
				oms_basetraf_event_print (traf_event_ptr);
				}
			}
		}
	
    /* Now add events for each destination.						*/
	
    /* For each destination, determine how many traffic level changes there */
	/* will be.  Each of these changes will cause this process to send out a*/
    /* special tracer packet towards the destination. This happens in time 	*/
	/* order so we want to place these events in a single time-ordered 		*/
	/* structure. To do this, we first built a list of these events; then we*/
    /* compact the list into an array. 										*/

    /* To perform counting, look at each destination; obtain general 		  */
	/* information about the traffic between this node and these destinations.*/
    
    for (i = 0; i < num_out_demands; i++)
		{		
		/* Initialize all loop variables */
		dest_set = OPC_FALSE;

		/* Use the list of demands diverging from this node. */
		/* Extract a demand from the list. 					 */		
		traffic_demand_info_ptr = (OmsT_Traffic_Demand_Info*)
			op_prg_list_remove (&outgoing_demands_list, OPC_LISTPOS_HEAD);
		
		/* Get the demand's object id */
		demand_objid = traffic_demand_info_ptr->dmnd_objid;  
		
		/* Get the time the bgutil flow in this demand       */
		/* is to start - this per-demand bgutil start        */
		/* time defaults to simulation attribute "Background */
		/* Traffic Start Delay" (read in initial_offset)     */	
		per_demand_start_time = traffic_demand_info_ptr->demand_start_time; 
		
		if (per_demand_start_time == DEFAULT_TRAFFIC_START_TIME)
			per_demand_start_time = initial_offset; 
		
		/* Obtain a dispersal offset that will be used to spread out start 	*/
		/* and end times of	traf_events across the simulation.	The total 	*/
		/* offset will be constant for all traf_events for a given src/dest */
		/* conversation pair.												*/
		src_max_dispersal_offset = max_dispersal_offset + op_dist_uniform (max_dispersal_offset);
		
		per_demand_start_time += src_max_dispersal_offset;
		
		/* Get the destination of this outgoing demand */		
		dest_objid = traffic_demand_info_ptr->far_end_objid; 

		/* Obtain a hierarchical name for this destination */	
		oms_tan_hname_get(dest_objid, dest_hname); 
	
		conversation_ptr = &(agenda.conversation_info_array [num_in_demands + i]);
		
		/* Initialize the conversation_ptr. */
		conversation_ptr->demand_objid				= demand_objid;
		conversation_ptr->at_src_flow_id 			= oms_basetraf_get_flow_index();
		conversation_ptr->pk_size_pdf 				= OmsC_Bgutil_Unknown;
		conversation_ptr->pk_size_var 				= -1.0;
		conversation_ptr->ia_time_pdf 				= OmsC_Bgutil_Unknown;	
		conversation_ptr->ia_time_var 				= -1.0;
		conversation_ptr->ete_delay_stathandle_ptr  = &ete_delay_stathndl;
		conversation_ptr->tracer_pks_per_interval 	= OMSC_BASETRAF_DEFAULT_NUM_TR_PKTS;
		conversation_ptr->start_overhead_at_layer 	= -1;
		conversation_ptr->stat_info_ptr	= OPC_NIL;
		conversation_ptr->explicit_traffic_ratio = 0.0;
	    conversation_ptr->explicit_traffic_params_ptr = OPC_NIL;
		
		/* Unless explicitly specified, we won't model ATM overhead. */
		/* In particular, since for traffic defined on ATM VCs there */
		/* is no attribute to turn on ATM overhead modeling, traffic */
		/* defined on ATM VCs will not incur additional ATM overhead.*/
		conversation_ptr->model_atm_overhead    	= OPC_FALSE;
		
		/* Obtain default bgutil PDF information. The function will retrieve */
		/* the PDF information from the bgutil config node if it exists. If  */
		/* the node does not exist the function sets exponential PDF for     */
		/* both the packet size and interarrival time.                       */
		default_traf_info_ptr = oms_bgutil_config_info_retrieve ();
		
		/* Initialize the default PDF settings. */
		if (default_traf_info_ptr != OPC_NIL)
			{
			conversation_ptr->pk_size_pdf = default_traf_info_ptr->pk_pdf;
			conversation_ptr->pk_size_var = default_traf_info_ptr->pk_variance;
			conversation_ptr->ia_time_pdf = default_traf_info_ptr->ia_pdf;
			conversation_ptr->ia_time_var = default_traf_info_ptr->ia_variance;
			}

		/* Set traffic characteristics for both IP and ATM */		
		if (op_ima_obj_attr_exists (demand_objid, "Traffic Characteristics"))
			{
			op_ima_obj_attr_get(demand_objid, "Traffic Characteristics", &cmpd_objid);
			bgutil_specs_objid = op_topo_child (cmpd_objid, OPC_OBJTYPE_GENERIC, 0);
			}
		else
			{
			/* This should only happen in case of traffic defined on ATM VCs */
			bgutil_specs_objid = OPC_OBJID_INVALID; 
			}

	   	/* Get traffic mix settings. */		
		if (op_ima_obj_attr_exists (demand_objid, "Traffic Mix"))
			{
			/* This demand is a traffic flow.  */
			op_ima_obj_attr_get_dbl (demand_objid, "Traffic Mix", 
				&conversation_ptr->explicit_traffic_ratio);

 			/* Convert percents for Traffic Mix. */
			if (conversation_ptr->explicit_traffic_ratio > 0.0)
				conversation_ptr->explicit_traffic_ratio *= 0.01;

 	        /* Register the demand statistics. */
		    conversation_ptr->stat_info_ptr = 
				oms_basetraf_demand_stat_info_init (demand_objid);
			}
		else
			{
			/* This demand is a connection. */
			if (traffic_demand_info_ptr->traffic_mix > 0.0)
				conversation_ptr->explicit_traffic_ratio =
				traffic_demand_info_ptr->traffic_mix;
			}

		
		/* We need to also have a network address for this destination. 	*/
		/* Although, this address is opaque to us, we can still provide it 	*/
		/* to the user of the agenda as a generic pointer. This assumes that*/
	    /* all nodes in the system have already	completed address 			*/
		/* registration via oms_basetraf-- at least for this protocol.		*/
		
		if (protocol == OmsC_Protocol_IP)
			{
			/* parse and set the IP-specific attributes        */
			/* in the protocol info field of the conversation. */
			dest_set = ip_basetraf_protocol_parse(&conversation_ptr->protocol_info, 
				my_hname, dest_hname,stat_annotate_string, bgutil_specs_objid, 
				demand_objid, dest_objid, OPC_TRUE /*is_src_to_dest_traffic*/, 
				traffic_demand_info_ptr->is_traffic_from_vc);

			/* Get the segmentation/overhead starting layer.	*/
			if (op_ima_obj_attr_exists (demand_objid, "Overhead/Segmentation"))
				op_ima_obj_attr_get(demand_objid, "Overhead/Segmentation", &conversation_ptr->start_overhead_at_layer);
			
			}
		else if (protocol == OmsC_Protocol_ATM)
			{
			/* parse and set the ATM-specific attributes       */
			/* in the protocol info field of the conversation. */
			dest_set = atm_basetraf_protocol_parse(&conversation_ptr->protocol_info, dest_objid, 
				bgutil_specs_objid, demand_objid, 
				traffic_demand_info_ptr->is_traffic_from_vc);
			
			if (op_ima_obj_attr_exists (demand_objid, "ATM Overhead"))
				{
				/* Get the ATM overhead modeling mode. */
				op_ima_obj_attr_get(demand_objid, "ATM Overhead", 
					&conversation_ptr->model_atm_overhead);
				}
			
			}
		else if (protocol == OmsC_Protocol_FC)
			{
			/* parse and set the FC specific attributes        */
			/* in the protocol info field of the conversation. */
			dest_set = fc_basetraf_protocol_parse(&conversation_ptr->protocol_info, dest_objid, 
				bgutil_specs_objid, demand_objid);
			}
        else if (protocol == OmsC_Protocol_FR)
			{
			/* No need to parse and any FR specific attributes. */
			dest_set = OPC_TRUE;
			}
   
		
		if (dest_set)   
			{
			/* Store the conversation specific data in the agenda's 	*/
			/* conversation info array. 								*/
			/* i + num_in_demands is the conversation index (we have already	*/
		    /* had num_in_demands conversations)								*/
			conversation_ptr->dest_objid = dest_objid;
			
			if ((bgutil_specs_objid != OPC_OBJID_INVALID) && 
				(op_ima_obj_attr_exists (bgutil_specs_objid, "Tracer Packets Per Interval")))
				{
				op_ima_obj_attr_get(bgutil_specs_objid, "Tracer Packets Per Interval", 
					&conversation_ptr->tracer_pks_per_interval);
				}
			else
				conversation_ptr->tracer_pks_per_interval = DEFAULT_PKS_PER_INTERVAL; 
			
			if ((conversation_ptr->tracer_pks_per_interval == DEFAULT_PKS_PER_INTERVAL)&&
				(op_ima_sim_attr_exists ("Tracer Packets Per Interval") == OPC_TRUE))
				{
				op_ima_sim_attr_get (OPC_IMA_INTEGER, "Tracer Packets Per Interval", 
					&conversation_ptr->tracer_pks_per_interval);
				}
			
			if (bgutil_specs_objid != OPC_OBJID_INVALID)
				{				
				op_ima_obj_attr_get(bgutil_specs_objid, "Packet Size PDF", 
					pkt_size_pdf_str);
			
				op_ima_obj_attr_get(bgutil_specs_objid, "Packet Interarrival Time PDF", 
					pkt_iatime_pdf_str);
				}
			else
				{
				strcpy (pkt_size_pdf_str, "Default"); 
				strcpy (pkt_iatime_pdf_str, "Default"); 
				}
			
			/* Check whether PDFs for pk_size is set to "Default" */
			if (strcmp (pkt_size_pdf_str, "Default") == 0)
				{
				/* Do nothing. Keep the default settings. */
				}
			else
				{
				/* Store packet size PDF details of this flow */
				oms_basetraf_bgutil_pdf_details_parse (pkt_size_pdf_str,
					&conversation_ptr->pk_size_pdf, &conversation_ptr->pk_size_var);
					
				/* User specifies the second argument of the packet size PDF packet in bytes, */
				/* but we will be using bits. Make the necessary conversions for the normal   */ 
				/* and uniform distributions.                                                 */
				if (conversation_ptr->pk_size_pdf == OmsC_Bgutil_Normal)
					{
					/* Normal distribution. The variance scales as a square  */
					/* of the mean and should be therefore multiplied by 64. */         
					conversation_ptr->pk_size_var *= 64.0;
					}
				else if (conversation_ptr->pk_size_pdf == OmsC_Bgutil_Uniform)
					{
					/* Uniform distribution. Multiply the second argument which */ 
					/* in this case is the minimum outcome by 8.                */
					conversation_ptr->pk_size_var *= 8.0;
					}
				}

			/*  Check whether PDFs for ia_time is set to "Default" */
			if (strcmp (pkt_iatime_pdf_str, "Default") == 0)
				{
				/* Do nothing. Keep the default settings. */
				}
			else
				{
				/* Store packet inter-arrival time PDF details of this flow */
				oms_basetraf_bgutil_pdf_details_parse (pkt_iatime_pdf_str,
					&conversation_ptr->ia_time_pdf, &conversation_ptr->ia_time_var);
				}

			/* Remember the bps profile handle */
			bps_profile_hndl = traffic_demand_info_ptr->bps_profile_handle; 
		
			
			if (traffic_demand_info_ptr->pk_size_for_pps_profile < 0.0)
				{
				/* A negative value means the packet size should be calculated */
			    /* from the pps_profile. Set the profile handle.               */

				pps_profile_hndl = traffic_demand_info_ptr->pps_profile_handle; 
				}
			else
				{
				pps_profile_hndl = PRGC_NIL_PROFILE_HANDLE; 
				}

			if (trace_active == OPC_TRUE)
				{
				sprintf (msg0, "==> To destination (%s)", dest_hname); 
				sprintf (msg1, "    All specified times will have an added offset of (%f)", 
					per_demand_start_time);
				op_prg_odb_print_minor (msg0, msg1, 
					"          start time            end time            bits/sec             pks/sec", OPC_NIL);
				}

			/* Do not let this demand's background traffic start beyond end of sim */
			if (per_demand_start_time > omsi_basetraf_sim_duration)
				per_demand_start_time = omsi_basetraf_sim_duration; 
						
		    /* Get the time interval for which the bgutil flow in this */
			/* demand is to last - this time interval defaults to the  */
			/* simulation duration, short of any user specification.   */
			if (op_ima_obj_attr_exists (demand_objid, "Traffic Duration"))
				{
				/* Extracting the traffic duration from a traffic flow demand */
				op_ima_obj_attr_get (demand_objid, "Traffic Duration", &per_demand_duration); 
				}
			else if (op_ima_obj_attr_exists (demand_objid, "Deletion Time"))
				{
				/* Extracting the traffic duration from a VC demand */
				op_ima_obj_attr_get (demand_objid, "Deletion Time", &per_demand_duration); 
				if (per_demand_duration != DEFAULT_TRAFFIC_DURATION)
					{
					/* Adjust the Deletion Time value read into per_demand_duration      */
					/* from a point of time to a duration (i.e. length of time interval) */
					per_demand_duration = per_demand_duration - per_demand_start_time; 
					
					/* Provide for exceptional cases, when Deletion Time occurs */
					/* before the Start Time - in those cases, Deletion Time is */
					/* set to the default (i.e. end of sim deletion time).      */
					if (per_demand_duration < 0)
						per_demand_duration = DEFAULT_TRAFFIC_DURATION; 
					}
				}
			else
				{
				per_demand_duration = DEFAULT_TRAFFIC_DURATION; 
				}
			   
			if (per_demand_duration == DEFAULT_TRAFFIC_DURATION)
				{
				per_demand_duration = omsi_basetraf_sim_duration - per_demand_start_time;
				}
			
			/* We can allow this demand's background traffic's end to occur beyond */
			/* end of sim. Otherwise, we may make the tracer frequency depend on   */
			/* the simulation end. A user who changes the end of sim, should not   */
			/* experience a change in the behavior at any time that falls before   */	
			/* both the old and the new end of simulation. */
			
			/* Get the traffic scaling factor - both the bps and pps values */
			/* will be scaled by this factor. This factor is set on a per   */
			/* demand basis - the default comes from a simulation attribute.*/
			if (op_ima_obj_attr_exists (demand_objid, "Traffic Scaling Factor"))
				{
				op_ima_obj_attr_get(demand_objid, "Traffic Scaling Factor", &growth_factor);
				}
			else
				{
				growth_factor = DEFAULT_GROWTH_FACTOR; 
				}
			
			if (growth_factor == DEFAULT_GROWTH_FACTOR)
				{
				growth_factor = scaling_factor; 
				}

			/* extract the events corresponding to the traffic levels */
			/* in the pps and bps profiles							  */
			oms_profile_generate_events (pps_profile_hndl, bps_profile_hndl, per_demand_start_time,
				per_demand_duration, omsi_basetraf_sim_duration - per_demand_start_time, 
				growth_factor, &traf_header_num_intervals, &per_demand_event_list, 
				&conversation_ptr->pk_size_std_dev, num_in_demands + i,
				omsi_basetraf_sim_duration, trace_active, omsi_basetraf_cmo_h,
			    traffic_demand_info_ptr->far_end_objid,	
				traffic_demand_info_ptr->pk_size_for_pps_profile);

			/* If the simulation duration is less than the demand start time, generate a sim log.	*/
			if (omsi_basetraf_sim_duration == per_demand_start_time)
				oms_basetraf_demand_start_time_log_write (demand_objid);
			
			/* By now, all necessary attributes are read for this demand */
			/* we can free its pointer */
			op_prg_mem_free (traffic_demand_info_ptr);
			
			/* Once the per_demand_event list is created, */
			/* release the profiles from memory.          */
			prg_profile_unload (bps_profile_hndl);
			prg_profile_unload (pps_profile_hndl);	
			
			/* If one (or both) of the pps/bps profiles is empty,*/
			/* no events will be entered in the agenda on behalf */
			/* of this demand. */
			if(traf_header_num_intervals > 0)
				{
				/* Loop through the list of traffic events created for this demand   */
				/* and insert pointers to these events in the list traf_event_list.  */
				/* traf_event_list is a list maintaing in time-sorted order all the  */
				/* events associated with demands leaving this node. 				 */ 
				for (j = 0; j < traf_header_num_intervals-1; j++)
					{
					prg_list_insert (&traf_event_list, &per_demand_event_list[j], 0);
					if (trace_active == OPC_TRUE)
						{
						/* We are tracing, so print out all events as they*/
						/* are added to	the event list.					  */
						oms_basetraf_event_print (&per_demand_event_list[j]);
						}
					}
			
				/* Adding the final zero-setting event separately */
				/* for the sake of a customized debug message.    */
				prg_list_insert (&traf_event_list, 
					&per_demand_event_list[traf_header_num_intervals-1], 0);

				if (trace_active == OPC_TRUE)
					{
					/* We are tracing, so print out all events as they are 	*/
					/* added to	the event list.								*/
					sprintf (msg0, "Adding final event to set bits and pks to 0.0 at start time: %20.5f", 
						per_demand_event_list[j].start_time);
					op_prg_odb_print_minor (msg0, OPC_NIL);	
					}
				}
			}
		}
	
    /* Store the number of convesations so clients can allocate resources appropriately. */
    agenda.num_conversations = num_in_demands + num_out_demands; 

    /* Determine the number of events.	*/
    agenda.event_count = prg_list_size (&traf_event_list);

    if (agenda.event_count > 0)
		{
		PrgT_List_Cell			* cell_ptr;
		OmsT_Basetraf_Event**	epptr;
		
		/* Allocate the array of pointers to all traffic events outbound from this node */
		epptr = agenda.event_ptr_array = (OmsT_Basetraf_Event**) 
			prg_mem_alloc(sizeof(OmsT_Basetraf_Event*) * agenda.event_count);
		
		/* Copy information from the list into the array. */
		for (cell_ptr = prg_list_head_cell_get (&traf_event_list);
			 cell_ptr; cell_ptr = prg_list_cell_next_get (cell_ptr))
			{
			/* copy the i_th event as we remove it from the list (this way we are always removing from the head). */
			OmsT_Basetraf_Event* traf_event_ptr = (OmsT_Basetraf_Event*)
				prg_list_cell_data_get (cell_ptr);
			*(epptr++) = traf_event_ptr;
			}

		// deallocate list cells (but not data pointed by the list cells)
		prg_list_clear (&traf_event_list, OPC_NIL);

		// order events by start_time
		qsort (agenda.event_ptr_array, agenda.event_count,
			sizeof (OmsT_Basetraf_Event*), oms_basetraf_event_qsort);

		/* If the agenda is non-empty, then schedule endsim interrupt for writing stats for all out demands.	*/
		for (i = 0; i < num_out_demands;i++)
			{
			conversation_ptr = &(agenda.conversation_info_array [num_in_demands + i]);
   			if (conversation_ptr->stat_info_ptr != OPC_NIL) 
 				oms_basetraf_demand_endsim_stats_update ((void *) conversation_ptr, 0);
			}

		}

    /* Return our agenda.  This agenda should be safe to use by the */
    /* rest of the basetraf	package even if it is empty.			*/
    FRET (agenda);	    
    }

static void
oms_basetraf_invalid_demand_rr_info_update (OmsT_Basetraf_Conversation_Info* conversation_ptr, 
											const char* dest_hname, const char* reason_str)
	{
	List*						line_lptr;
	IpT_Conversation_Info* 		ip_conv_info_ptr = OPC_NIL;
	static OmsT_Ext_File_Handle	rte_file_hndl = OPC_NIL;
	char*						line_info_string_ptr;
	static int					line_seq_num = -1;
	char						src_name [256];
	char						line_info_string [512];
	
	/** This function creates entries in the conversation flow		**/
	/** routes GDF file for the invalid IP demands, which won't		**/
	/** generate any tracer packets. The argument reason_str		**/
	/** contains information on why the demand is invalid.			**/	
	FIN (oms_basetraf_invalid_demand_rr_info_update (conversation_ptr, dest_hname, reason_str));
	
	/* Create the temporary list that will contain the entries of	*/
	/* route record information.									*/
	line_lptr = op_prg_list_create ();
	
	/* Get the protocol specific information of the conversation.	*/	
	ip_conv_info_ptr = (IpT_Conversation_Info *) conversation_ptr->protocol_info;
	
	/* Obtain a handle to the GDF file if needed.					*/
	if (rte_file_hndl == OPC_NIL)
		{
		rte_file_hndl = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "conv_flow_routes", OMSC_EXT_FILE_GDF);
		}

	/* Create the first entry and add it to list. It is information	*/
	/* about the flow itself:										*/
	/*  1. Source name												*/
	/*  2. Destination name											*/
	/*	3. Time at which this tracer is being generated.			*/
	/*  4. A unique generation index.								*/
	/*  5. The name of the demand.									*/
	oms_tan_hname_get (op_topo_parent (my_id), src_name);
	sprintf (line_info_string, "\n\n%s,%s,%.2f,%d,%s", src_name, dest_hname, op_sim_time (), 
		line_seq_num--, ip_conv_info_ptr->demand_name);			
	line_info_string_ptr = prg_string_copy (line_info_string);
	op_prg_list_insert (line_lptr, line_info_string_ptr, OPC_LISTPOS_HEAD);

	/* Second entry is the name of the source node.					*/
	sprintf (line_info_string, "%s", src_name);			
	line_info_string_ptr = prg_string_copy (line_info_string);
	op_prg_list_insert (line_lptr, line_info_string_ptr, OPC_LISTPOS_TAIL);
	
	/* Third entry is the reason why the demand could not be routed.*/
	sprintf (line_info_string, reason_str);			
	line_info_string_ptr = prg_string_copy (line_info_string);
	op_prg_list_insert (line_lptr, line_info_string_ptr, OPC_LISTPOS_TAIL);
	
	/* Write information into the file.								*/
	oms_rr_info_record_in_file_core (rte_file_hndl, line_lptr, OPC_NIL);
	
	/* Destroy the temporary list.									*/
	op_prg_mem_free (line_lptr);
	
	FOUT;
	}

static Compcode 
oms_basetraf_ip_address_info_read (OmsT_Basetraf_Conversation_Info* conversation_ptr,
	Boolean is_src_to_dest_traffic, const char** reason_sptr)
	{
	IpT_Conversation_Info*		ip_conv_info_ptr;
	InetT_Address				temp_addr;
	Compcode					address_status;
	Objid						demand_objid;
	OmsT_Conv_Addr_Info*		addr_info_ptr;

	/** This function determines the source and destination address	**/
	/** for a demand. This is called only for IP traffic flows. It	**/
	/** handles the case where src and/or dest address is set to	**/
	/** auto-assigned. It is called from oms_basetraf_packet_gen..	**/
	FIN (oms_basetraf_ip_address_info_read ());
	
	ip_conv_info_ptr = (IpT_Conversation_Info*) conversation_ptr->protocol_info;
	demand_objid = conversation_ptr->demand_objid;

	if (!is_src_to_dest_traffic)
		{
		/* This is the dest to src packet. Since it precedes the source */
		/* to dest traffic, resolve the addresses here, and set the 	*/
		/* values back on the attributes so that the other end can use	*/
		/* these values without going through the resolution logic.		*/	
		address_status = ip_support_demand_info_read (ip_conv_info_ptr, demand_objid, reason_sptr); 

		/* Set the address info in the demand state so that the other	*/
		/* end can read the addresses without going through the 		*/
		/* resolution logic again.										*/
		addr_info_ptr = (OmsT_Conv_Addr_Info *) op_prg_mem_alloc (sizeof (OmsT_Conv_Addr_Info));

		addr_info_ptr->src_addr = inet_address_copy (ip_conv_info_ptr->src_addr);
		addr_info_ptr->dest_addr = inet_address_copy (ip_conv_info_ptr->dest_addr);
		addr_info_ptr->actual_src_addr = inet_address_copy (ip_conv_info_ptr->actual_src_addr);
		addr_info_ptr->actual_dest_addr = inet_address_copy (ip_conv_info_ptr->actual_dest_addr);
		addr_info_ptr->failure_reason_str = *reason_sptr;
		
		op_ima_obj_state_set (demand_objid, (void *) addr_info_ptr);

		/* Flip the source and dest since this is the reverse 		*/
		/* tracer packet.											*/
		temp_addr = ip_conv_info_ptr->src_addr;
		ip_conv_info_ptr->src_addr = ip_conv_info_ptr->dest_addr;
		ip_conv_info_ptr->dest_addr = temp_addr;	
		temp_addr = ip_conv_info_ptr->actual_src_addr;
		ip_conv_info_ptr->actual_src_addr = ip_conv_info_ptr->actual_dest_addr;
		ip_conv_info_ptr->actual_dest_addr = temp_addr;
		} /* End If (this is dest to src traffic (reverse tracer packet) */
	else
		{
		/* If this is source to dest traffic, then the resolution would	*/
		/* have been done by the other end (destination). These 		*/
		/* addresses will be present in the demand state. We will need	*/
		/* to read these addresses only for the FIRST src to dest 		*/
		/* packet and set it in the conversation information. 			*/
		if (inet_address_equal (ip_conv_info_ptr->dest_addr, InetI_Default_v4_Addr))
			{
			/* Addresses have not been read from the demand state.	*/
			addr_info_ptr = (OmsT_Conv_Addr_Info *) op_ima_obj_state_get (demand_objid);
			op_ima_obj_state_set (demand_objid, OPC_NIL);

			/* Demand state will be empty if there was no dest-to-src traffic	*/
			/* was sent before the src-to-dest traffic. This can happen in two	*/
			/* cases - IP multicast demands, misconfigured demands (demands 	*/
			/* that do not end on IP devices etc).								*/
			if (OPC_NIL == addr_info_ptr)
				{
				if (OMSC_BASETRAF_MCAST_DEST_OBJID == conversation_ptr->dest_objid)
					{
					address_status = ip_support_mcast_demand_info_read (ip_conv_info_ptr, demand_objid, reason_sptr);
					}
				else
					{
					*reason_sptr = "Invalid demand src/dest info";
					address_status = OPC_COMPCODE_FAILURE;
					}
				FRET (address_status);
				}
			
			/* Normal unicast demand. Addresses were resolved at the time of	*/
			/* sending the reverse dest-to-src tracer packet. 					*/

			/* Do not make copies, do not destroy original addrs.	*/
			ip_conv_info_ptr->dest_addr = addr_info_ptr->dest_addr;
			ip_conv_info_ptr->src_addr = addr_info_ptr->src_addr;
			ip_conv_info_ptr->actual_src_addr = addr_info_ptr->actual_src_addr;
			ip_conv_info_ptr->actual_dest_addr = addr_info_ptr->actual_dest_addr;
			*reason_sptr = addr_info_ptr->failure_reason_str;

			op_prg_mem_free (addr_info_ptr);
			}

		/* If the source or the destination address is a v6 	*/
		/* link local address, then we will try to resolve the	*/
		/* address again, in the hopes of finding a global 		*/
		/* address this time around.							*/
		ip_support_demand_addresses_reresolve_if_v6ll (ip_conv_info_ptr, demand_objid);

		address_status = (inet_address_valid (ip_conv_info_ptr->dest_addr)) ? OPC_COMPCODE_SUCCESS: OPC_COMPCODE_FAILURE;
		} /* End Else (this is src to dest traffic) 	*/
			
	FRET (address_status);
	}

static void
oms_basetraf_demand_start_time_log_write (Objid demand_objid)
	{
	FIN (oms_basetraf_demand_start_time_log_write ());
	if (config_log_handle_not_created)
		{
		config_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, "Background Traffic", "Demands", 1);
		op_prg_log_handle_severity_set (&config_log_handle, PrgC_Log_Severity_Warning);
		config_log_handle_not_created = OPC_FALSE;
		}
				
	op_prg_log_entry_write (config_log_handle,
		"WARNING: \n"
	   	"There is at least one demand whose start time is greater than simulation duration. "
		"This demand will not be set up.\n\n"
		"SYMPTOMS: \n"
		" (1) Demand(s) will not be routed. \n"
		" (2) Link throughputs may be less than expected. \n"
		"\n"
		"SUGGESTIONS: \n"
		"Demand start time can be configured using the "
	    "global attribute \"Background Traffic Start Delay\" "
		"or the attribute \"Traffic Start Time\" on the demand. "
		"Please ensure that these values are longer than the "
		"simulation duration."
		);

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
	void oms_basetraf_src (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_basetraf_src_init (int * init_block_ptr);
	void _op_oms_basetraf_src_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_basetraf_src_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_basetraf_src_alloc (VosT_Obtype, int);
	void _op_oms_basetraf_src_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_basetraf_src (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_basetraf_src ());

		{


		FSM_ENTER ("oms_basetraf_src")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (register) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "register", "oms_basetraf_src [register enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_basetraf_src [register enter execs]", state0_enter_exec)
				{
				/* Get the generation index variable to be shared */
				/* with all other code generating tracer packets. */
				/* This sharing is to ensure uniqueness of tracer */
				/* packet generation index across the network.    */
				generation_index_ptr = oms_basetraf_generation_index_get ();
				
				/* We need to get  the simulation attribute specifying 	*/
				/* the time to delay background traffic 				*/
				/* to allow the routing tables time to stabilize.		*/ 
				if (found_sim_basetraf_delay == OPC_FALSE)
					{
					/* found_sim_basetraf_delay and sim_basetraf_delay are static variables */
					/* so we only need to do this once for all oms_basetraf_src processes. 	*/
					found_sim_basetraf_delay = OPC_TRUE;
				
					/* Avoid prompting in case the attribute is not specified. */
					if (op_ima_sim_attr_exists ("Background Traffic Start Delay") == OPC_TRUE)
						{
						op_ima_sim_attr_get (OPC_IMA_DOUBLE ,
							"Background Traffic Start Delay", &sim_basetraf_delay);
						}
					else
						{
						/* If the attr is not specified, we'll use a delay of 10 seconds, 	*/
						/* which is usually long enough for the routing tables to converge. */
						sim_basetraf_delay = 150.0;
						}
					
					/* Also get the value for the simulation attribute traffic growth factor*/
					if (op_ima_sim_attr_exists ("Traffic Scaling Factor") == OPC_TRUE)
						{
						op_ima_sim_attr_get (OPC_IMA_DOUBLE, 
							"Traffic Scaling Factor", &traffic_growth_factor);
						}
					else
						{
						/* If the simulation attribute is not set, set it to 1.0	*/
						traffic_growth_factor = 1.0;
						}
					
					/* Define the number of tracer packets we send per given period of	*/
					/* constant utilization. We repeat packets to provide robustness in	*/
					/* the case of a packet being dropped, as well as increasing the	*/
					/* response to a change in routing.					   				*/
					if (op_ima_sim_attr_exists ("Tracer Packets Per Interval") == OPC_TRUE)
						{
						op_ima_sim_attr_get (OPC_IMA_INTEGER, 
							"Tracer Packets Per Interval", &basetraf_pkt_repeat_num);
						}
					else
						{
						basetraf_pkt_repeat_num = 2;
						}
				
					if (op_ima_sim_attr_exists ("Tracer Packet Redundancy") == OPC_TRUE)
						{
						op_ima_sim_attr_get (OPC_IMA_INTEGER, 
							"Tracer Packet Redundancy", &basetraf_pkt_redundant);
						}	
					else
						{
						basetraf_pkt_redundant = 1;
						}
					}
				
				/* Save the local object ID, used in various parts of this process model. 	*/
				my_id = op_id_self ();
				
				/* The protocol should be passed as argmem; access and store it.	*/
				{
				void *arg_mem_ptr = op_pro_argmem_access ();
				if (arg_mem_ptr != OPC_NIL)
					my_protocol = *((OmsT_Protocol*) arg_mem_ptr);
				}
				
				/* Create a stathandle to store the end to end delays for the packets sent	*/
				/* out of this node.														*/
				if (my_protocol == OmsC_Protocol_IP)
					{
					ete_delay_stathndl = op_stat_reg ("IP.Background Traffic Delay --> (sec)",
						OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					}
				else if (my_protocol == OmsC_Protocol_ATM)
					{
					ete_delay_stathndl = op_stat_reg ("ATM.Background Traffic Delay --> (sec)",
						OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					}
				else if (my_protocol == OmsC_Protocol_FC)
					{
					ete_delay_stathndl = op_stat_reg ("Fibre Channel.Background Traffic Delay --> (sec)",
						OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					}
				
				/* Create a trace name to reflect the underlying protocol. */
				if (my_protocol == OmsC_Protocol_IP)
					{
					strcpy (trace_name, "oms_basetraf_src");
					}
				else if (my_protocol == OmsC_Protocol_ATM)
					{
					strcpy (trace_name, "ams_basetraf");
					}
				else if (my_protocol == OmsC_Protocol_FC)
					{
					strcpy (trace_name, "fc_basetraf");
					}
				else if (my_protocol == OmsC_Protocol_FR)
					{
					strcpy (trace_name, "fr_basetraf");
					}
				else
					{
					trace_name [0] = '\0';
					}
				
				/* Obtain our parent prohandle so we can invoke the parent when we have		*/
				/* generated a tracer packet.												*/
				my_process_handle = op_pro_self ();
				my_process_id = op_pro_id (my_process_handle);
				parent_prohandle = op_pro_parent (my_process_handle);
				
				/* Obtain a pointer to the shared child-parent memory used to give tracer 	*/
				/* packets to the parent process.  Also, assign my_addr_ptr correctly.		*/
				if (my_protocol == OmsC_Protocol_IP)
					{
					ip_ptc_mem_ptr = (IpT_Ptc_Memory *) op_pro_parmem_access ();
					my_addr_ptr = &my_ip_addr;
					}
				else if (my_protocol == OmsC_Protocol_ATM)
					{
					atm_ptc_mem_ptr = (AmsT_Basetraf_Oms_Ptc_Mem *) op_pro_parmem_access ();
					my_addr_ptr = &my_atm_addr;
					}
				else if (my_protocol == OmsC_Protocol_FC)
					{
					fc_ptc_mem_ptr = (FcT_Basetraf_Ptc_Mem *) op_pro_parmem_access ();
					
					/* get the address from the parent to child memory */
					my_fc_addr.domain_id = fc_ptc_mem_ptr->port_addr_ptr->domain_id;
					my_fc_addr.area_id 	 = fc_ptc_mem_ptr->port_addr_ptr->area_id;
					my_fc_addr.port_id	 = fc_ptc_mem_ptr->port_addr_ptr->port_id;
					
					my_addr_ptr = &my_fc_addr;
					}
				else if (my_protocol == OmsC_Protocol_FR)
					{
				    /* No address needed for frame relay, VC connection will be used instead. */	
					my_addr_ptr = OPC_NIL;
					}
				
				
				/* For FC and FR, the address is already known or not required. For IP, the 	*/
				/* address may not be ready at this time (for v6), so we will resolve it later.	*/
				/* So the addr_get () function will need to be called only for ATM.				*/
				if ((my_protocol == OmsC_Protocol_FC) || (my_protocol == OmsC_Protocol_FR) || (my_protocol == OmsC_Protocol_IP))
					{
					address_compcode = OPC_COMPCODE_SUCCESS;
					}
				else
				    {
					/* Obtain the address of this node; if there are several for this node, 	*/
					/* an arbitrary choice must  be made by the OMS package. 					*/
					address_compcode = oms_basetraf_node_addr_get  (op_topo_parent (my_id), my_protocol, my_addr_ptr);
					}
				
				
				if (address_compcode == OPC_COMPCODE_SUCCESS)
					{
					/* Register this node's address (IP, ATM, etc.) in a system wide registry */
					/* that supports mapping of hierarchical node names to addresses. 		  */
					/* Because oms_basetraf expects a permanent entity for this address 	  */
					/* (which, presumably it can keep as long as it wishes), we must issue it */
					/* a dynamically allocated copy. 										  */
					if (my_protocol == OmsC_Protocol_ATM)
						{
						int* temp_addr_ptr = (int*) op_prg_mem_alloc (sizeof (int));
						*temp_addr_ptr = *((int*) my_addr_ptr);
						oms_basetraf_node_addr_reg (op_topo_parent (my_id), my_protocol, 
							temp_addr_ptr);
						}
					else if (my_protocol == OmsC_Protocol_FC)
						{
						oms_basetraf_node_addr_reg (op_topo_parent (my_id), my_protocol, my_addr_ptr);
						}
				
					/* No address needed for frame relay, VC connection will be used instead.	*/
					/* No address registration required for IP, as there are no clients who	 	*/
					/* will query the database later on. Further, the address has not been		*/
					/* resolved yet.															*/
					}	
				
				/* Set a self interrupt for the next logical phase. This allows all of the	*/
				/* sources to register their addresses so that when we arrive at the second	*/
				/* phase, we can be sure the mapping is complete. 							*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				if (my_protocol == OmsC_Protocol_IP)
					{
					int	higher_layer_protocol_type;
					/** Register this process with the label basetraf and id**/
					/** "IpC_Protocol_Basetraf".				 			**/
				
					/* Set the protocol type.							*/
					higher_layer_protocol_type = IpC_Protocol_Basetraf;
				
					/* Register this higher layer protocol with	the		*/
					/* given higher layer protocol type.				*/
					Ip_Higher_Layer_Protocol_Register ("basetraf", &higher_layer_protocol_type);
					}
				/* ATM doesn't do this protocol registration.			*/
				
				/* Register the callback that will record the route in bgutil_tracer packets	*/
				/* and explicit packets as well.												*/
				
				/* We need to do this only once for each packet format.							*/
				if (rr_callback_registered == OPC_FALSE)
					{
					/* For tracer packets.	*/
					oms_rr_default_callback_register ("bgutil_tracer");
				
					/* For explicit demand packets.	*/
					oms_rr_default_callback_register ("demand_info");
				
					rr_callback_registered = OPC_TRUE;
					}
				
				iprmd_ptr = OPC_NIL;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"oms_basetraf_src")


			/** state (register) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "register", "oms_basetraf_src [register exit execs]")


			/** state (register) transition processing **/
			FSM_PROFILE_SECTION_IN ("oms_basetraf_src [register trans conditions]", state0_trans_conds)
			FSM_INIT_COND (NO_ADDRESS)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("register")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "NO_ADDRESS", "", "register", "stop", "tr_28", "oms_basetraf_src [register -> stop : NO_ADDRESS / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "register", "build", "tr_0", "oms_basetraf_src [register -> build : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (build) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "build", state1_enter_exec, "oms_basetraf_src [build enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_basetraf_src [build enter execs]", state1_enter_exec)
				{
				/* An agenda contains all of the traffic that needs to 		*/
				/* be generated and its timing information. 				*/
				/* Specify the initial delay to give rip time  				*/
				/* to stablize, and set the max dispersal to 10 sec to 		*/
				/* spread out traf_events over a 10 second interval.		*/
				
				traffic_agenda = oms_basetraf_agenda_build (my_id, 
					my_protocol, sim_basetraf_delay, 10.0, traffic_growth_factor);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (build) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "build", "oms_basetraf_src [build exit execs]")


			/** state (build) transition processing **/
			FSM_PROFILE_SECTION_IN ("oms_basetraf_src [build trans conditions]", state1_trans_conds)
			FSM_INIT_COND (AGENDA_EMPTY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("build")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "AGENDA_EMPTY", "", "build", "stop", "tr_9", "oms_basetraf_src [build -> stop : AGENDA_EMPTY / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, oms_basetraf_state_info_create  ();, "default", "oms_basetraf_state_info_create  ()", "build", "generate", "tr_30", "oms_basetraf_src [build -> generate : default / oms_basetraf_state_info_create  ()]")
				}
				/*---------------------------------------------------------*/



			/** state (generate) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "generate", state2_enter_exec, "oms_basetraf_src [generate enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"oms_basetraf_src")


			/** state (generate) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "generate", "oms_basetraf_src [generate exit execs]")


			/** state (generate) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, oms_basetraf_packet_generate();, "default", "oms_basetraf_packet_generate()", "generate", "generate", "tr_45", "oms_basetraf_src [generate -> generate : default / oms_basetraf_packet_generate()]")
				/*---------------------------------------------------------*/



			/** state (stop) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "stop", state3_enter_exec, "oms_basetraf_src [stop enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_basetraf_src [stop enter execs]", state3_enter_exec)
				{
				/* No basetraf to send.  We can safely end this process.*/
				op_pro_destroy (my_process_handle);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"oms_basetraf_src")


			/** state (stop) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "stop", "oms_basetraf_src [stop exit execs]")


			/** state (stop) transition processing **/
			FSM_TRANSIT_MISSING ("stop")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_basetraf_src")
		}
	}




void
_op_oms_basetraf_src_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_basetraf_src_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_basetraf_src_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_oms_basetraf_src_svar function. */
#undef my_ip_addr
#undef my_id
#undef my_process_id
#undef my_process_handle
#undef parent_prohandle
#undef traffic_agenda
#undef to_ip_ici_array
#undef address_compcode
#undef destination_array
#undef ete_delay_stathndl
#undef ip_ptc_mem_ptr
#undef my_protocol
#undef my_addr_ptr
#undef trace_name
#undef atm_ptc_mem_ptr
#undef my_atm_addr
#undef generation_index_ptr
#undef fc_ptc_mem_ptr
#undef my_fc_addr
#undef iprmd_ptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_basetraf_src_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_basetraf_src_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_basetraf_src)",
		sizeof (oms_basetraf_src_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_basetraf_src_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_basetraf_src_state * ptr;
	FIN_MT (_op_oms_basetraf_src_alloc (obtype))

	ptr = (oms_basetraf_src_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_basetraf_src [register enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_basetraf_src_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	oms_basetraf_src_state		*prs_ptr;

	FIN_MT (_op_oms_basetraf_src_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (oms_basetraf_src_state *)gen_ptr;

	if (strcmp ("my_ip_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_ip_addr);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_process_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_process_id);
		FOUT
		}
	if (strcmp ("my_process_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_process_handle);
		FOUT
		}
	if (strcmp ("parent_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->parent_prohandle);
		FOUT
		}
	if (strcmp ("traffic_agenda" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->traffic_agenda);
		FOUT
		}
	if (strcmp ("to_ip_ici_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_ip_ici_array);
		FOUT
		}
	if (strcmp ("address_compcode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->address_compcode);
		FOUT
		}
	if (strcmp ("destination_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->destination_array);
		FOUT
		}
	if (strcmp ("ete_delay_stathndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_delay_stathndl);
		FOUT
		}
	if (strcmp ("ip_ptc_mem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_ptc_mem_ptr);
		FOUT
		}
	if (strcmp ("my_protocol" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_protocol);
		FOUT
		}
	if (strcmp ("my_addr_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_addr_ptr);
		FOUT
		}
	if (strcmp ("trace_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->trace_name);
		FOUT
		}
	if (strcmp ("atm_ptc_mem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_ptc_mem_ptr);
		FOUT
		}
	if (strcmp ("my_atm_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_atm_addr);
		FOUT
		}
	if (strcmp ("generation_index_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->generation_index_ptr);
		FOUT
		}
	if (strcmp ("fc_ptc_mem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->fc_ptc_mem_ptr);
		FOUT
		}
	if (strcmp ("my_fc_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_fc_addr);
		FOUT
		}
	if (strcmp ("iprmd_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->iprmd_ptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

