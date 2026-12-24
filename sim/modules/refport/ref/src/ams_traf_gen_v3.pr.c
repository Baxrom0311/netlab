/* PROVENANCE: the reference's own process model atm/ams_traf_gen_v3.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m ams_traf_gen_v3 -mod_dirs C:\Users\Docker\nlgen_pr
 * (91731 bytes, 2577 lines as generated; sha256 952c2848c14e7b35e8f20c190504ff58b7ca3fb8197393bcdb2129f32fe93870).
 * The installation ships this model as a .pr.m only. Manifest row: model `ams_traf_gen_v3` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: ams_traf_gen_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_traf_gen_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A53 6B2B1A53 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <opnet.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_aal_interfaces.h>
#include <ams_atm_api.h>
#include <oms_pr.h>
#include <oms_stat_support.h>
#include <oms_auto_addr_support.h>
#include <string.h>
#include <oms_dist_support.h>

/* Maximum transmission size of a call (1000 gigabytes = 8e+12 bits).	*/
#define MAXIMUM_TRANSMISSION_SIZE_BITS  8e+12

/* Maximum packet size (1 megabyte = 8e+6 bits).	*/
#define MAXIMUM_PKT_SIZE_BITS  			8e+6

/* These are transition conditions. */
#define SIGNAL				((op_intrpt_type () == OPC_INTRPT_REMOTE) && 	\
							 (op_intrpt_code () == AMSC_INTERFACE_SIGNAL))

#define EST_CON		 		(SIGNAL && (primitive == AMSC_SETUP_Con))

#define REL_IND		 		(SIGNAL && (primitive == AMSC_RELEASE_Ind))

#define REL_CON		 		(SIGNAL && (primitive == AMSC_RELEASE_Con))

#define REL_REQ				(SIGNAL && (primitive == AMSC_RELEASE_Req))

/* Indication that a call is done, but the VC should not be torn down	*/
/* When PVCs are used for the call no release request should be sent 	*/
/* to the lower layers as the PVCs are supposed to exist forever. But	*/
/* the calls should continue to end and restart as it does in the case	*/
/* of SVCs. 															*/
#define CALL_COMPLETE		(REL_IND || (CALL_END && USING_PVC))

#define NEIGHBOR_NOTIFY		((op_intrpt_type () == OPC_INTRPT_REMOTE) && 	\
							 (op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))

#define NOTIFY_COMPLETE  	(ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)

#define	AMSC_AAL_SAP_SINK	2

#define SPVX_ORIG_NODE  	((conn_dest_addr == dest_addr) && (conn_src_addr == src_addr))

#define SPVX_DEST_NODE 		((conn_dest_addr == src_addr) && (conn_src_addr == dest_addr))


/* These are the ams_traf_gen self interrupt codes. */
#define	AMSC_TGEN_CALL_START  	0
#define AMSC_TGEN_CALL_END		1
#define AMSC_TGEN_DATA_GEN		2
#define AMSC_PVC_TEARDOWN		3
#define AMSC_SPVP_TEARDOWN		4

#define	AMSC_TGEN_NONE			-1

/* The ams_traf_gen process will output trace information if this conditional is true. */
#define LTRACE_ACTIVE 			(debug_mode && 									\
								 (op_prg_odb_ltrace_active ("ams") || 			\
								  op_prg_odb_ltrace_active ("ams_traf") || 		\
								  op_prg_odb_ltrace_active ("ams_traf_gen")))

#define LTRACE_CONNECT_ACTIVE 	(op_prg_odb_ltrace_active ("connect"))

#define	LTRACE_TRAF_ACTIVE		(op_prg_odb_ltrace_active ("traf_parm"))

#define LTRACE_CALL_INFO_PRINT	(op_prg_odb_ltrace_active ("call_info"))

typedef struct
	{
	OmsT_Dist_Handle		intarrival_dist_ptr;
	OmsT_Dist_Handle		pkt_size_dsptr;
	double					total_pkt_size;
	OmsT_Dist_Handle		call_duration_handle;
	double					transmission_size;
	OmsT_Dist_Handle		transmission_size_handle;
	OmsT_Dist_Handle		call_intarrival_distptr;
	} AmsT_Traf_Gen_Parms;

typedef struct
	{
	int							conn_reference;
	int 						dest_addr;
	AtmT_Conn_Type				conn_type;
	int							aal_type;
	int							row_num;
	Boolean						status_free;
	Boolean						established;
	Evhandle					next_pkt_handle;
	Evhandle					call_end_handle;
	double						spvx_call_end_time;
	AtmT_Connection_Handle		atm_conn_handle;
	AmsT_Traf_Gen_Parms*		traffic_gen_parms_ptr;
	} AmsT_Traf_Gen_Conn_Info;

EXTERN_C_BEGIN

/* Procedure declarations. */
static void 					ams_traf_gen_nbr_intrpt_proc (AmsT_Neighbor_Data*, AmsT_Neighbor_Desc*, void*);
static void 					ams_traf_gen_spurious_signal_handle (void);
static void 					ams_traf_gen_error(const char*, const char*, const char*);
static int	 					ams_traf_gen_aal_type_check (Objid source_conf_id, int* status);
static void						ams_traf_gen_obtain_arrival_parameters (AmsT_Traf_Gen_Parms* traf_gen_parms_ptr, 
																		Objid arr_parm_id);
static void 					ams_traf_gen_initialize_stats (void);
static Boolean					ams_traf_self_sink_check (void);
static void						ams_traf_gen_call_start(void*, int);
static void						ams_traf_gen_create_conn (AmsT_Traf_Gen_Conn_Info* conn_info_ptr, 
														AmsT_Traf_Gen_Conn_Info* connection_ptr, 
														int dest_addr, int src_atm_addr, int count);
static int						ams_traf_gen_dest_addr_select (	int src_atm_addr, int dest_addr);
static void						ams_traf_gen_send_data (void*, int);
static void						ams_traf_gen_aal1_data_gen (void*, int);
static void						ams_traf_gen_call_end (void*, int);
static void						ams_traf_gen_call_info_print (void);
static AmsT_Traf_Gen_Conn_Info* ams_traf_gen_spvx_conn_configure (AtmT_Connection_Handle, int, int);
static AmsT_Traf_Gen_Conn_Info* ams_traf_gen_connection_find (int, int, int, int);
static void						ams_traf_gen_addr_table_handle_get (void);

EXTERN_C_END


extern void*					ams_support_null_copy_proc (void* data_ptr);
extern void						ams_support_null_dealloc_proc (void* data_ptr);

/* Global statistic collectors */
int		global_actual_load_bits;
int		global_actual_load_pkts;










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
	int	                    		debug_mode                                      ;
	double	                 		avg_rate                                        ;
	Objid	                  		call_control_module_id                          ;
	char	                   		pid_string [128]                                ;
	int	                    		to_call_control_stream_index                    ;
	Objid	                  		my_id                                           ;
	List*	                  		proc_record_list                                ;
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;
	OmsT_Stat_Data*	        		delay_stat_data_ptr                             ;
	Stathandle	             		actual_load_bits_handle                         ;
	Stathandle	             		actual_load_pkts_handle                         ;
	Stathandle	             		actual_load_pps_handle                          ;
	Stathandle	             		actual_load_bps_handle                          ;
	Stathandle	             		global_actual_load_bits_handle                  ;
	Stathandle	             		global_actual_load_pkts_handle                  ;
	Stathandle	             		global_actual_load_pps_handle                   ;
	Stathandle	             		global_actual_load_bps_handle                   ;
	Stathandle	             		delay_handle                                    ;	/* Statistics for Delay and Delay variation  */
	Stathandle	             		delay_variance_handle                           ;
	int	                    		num_sources                                     ;
	List*	                  		conn_list                                       ;
	char	                   		proc_model_name[15]                             ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;
	Objid	                  		my_node_id                                      ;
	List*	                  		pvc_pvp_conn_list                               ;
	Objid	                  		comp_id                                         ;
	int	                    		conn_ref                                        ;
	char	                   		node_name[128]                                  ;
	AtmT_ATM_State*	        		atm_state_ptr                                   ;
	List*	                  		spvx_conn_handle_lptr                           ;
	double	                 		CBR_rate                                        ;
	int	                    		SDT_block_size                                  ;
	int	                    		PFC_payload_size                                ;
	int	                    		FEC_enable                                      ;
	double	                 		aal1_gen_interval                               ;
	int	                    		aal1_pkt_size                                   ;
	Boolean	                		self_sink_check_done                            ;
	Boolean	                		node_is_sink                                    ;
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;
	} ams_traf_gen_v3_state;

#define debug_mode              		op_sv_ptr->debug_mode
#define avg_rate                		op_sv_ptr->avg_rate
#define call_control_module_id  		op_sv_ptr->call_control_module_id
#define pid_string              		op_sv_ptr->pid_string
#define to_call_control_stream_index		op_sv_ptr->to_call_control_stream_index
#define my_id                   		op_sv_ptr->my_id
#define proc_record_list        		op_sv_ptr->proc_record_list
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define delay_stat_data_ptr     		op_sv_ptr->delay_stat_data_ptr
#define actual_load_bits_handle 		op_sv_ptr->actual_load_bits_handle
#define actual_load_pkts_handle 		op_sv_ptr->actual_load_pkts_handle
#define actual_load_pps_handle  		op_sv_ptr->actual_load_pps_handle
#define actual_load_bps_handle  		op_sv_ptr->actual_load_bps_handle
#define global_actual_load_bits_handle		op_sv_ptr->global_actual_load_bits_handle
#define global_actual_load_pkts_handle		op_sv_ptr->global_actual_load_pkts_handle
#define global_actual_load_pps_handle		op_sv_ptr->global_actual_load_pps_handle
#define global_actual_load_bps_handle		op_sv_ptr->global_actual_load_bps_handle
#define delay_handle            		op_sv_ptr->delay_handle
#define delay_variance_handle   		op_sv_ptr->delay_variance_handle
#define num_sources             		op_sv_ptr->num_sources
#define conn_list               		op_sv_ptr->conn_list
#define proc_model_name         		op_sv_ptr->proc_model_name
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define my_node_id              		op_sv_ptr->my_node_id
#define pvc_pvp_conn_list       		op_sv_ptr->pvc_pvp_conn_list
#define comp_id                 		op_sv_ptr->comp_id
#define conn_ref                		op_sv_ptr->conn_ref
#define node_name               		op_sv_ptr->node_name
#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define spvx_conn_handle_lptr   		op_sv_ptr->spvx_conn_handle_lptr
#define CBR_rate                		op_sv_ptr->CBR_rate
#define SDT_block_size          		op_sv_ptr->SDT_block_size
#define PFC_payload_size        		op_sv_ptr->PFC_payload_size
#define FEC_enable              		op_sv_ptr->FEC_enable
#define aal1_gen_interval       		op_sv_ptr->aal1_gen_interval
#define aal1_pkt_size           		op_sv_ptr->aal1_pkt_size
#define self_sink_check_done    		op_sv_ptr->self_sink_check_done
#define node_is_sink            		op_sv_ptr->node_is_sink
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_traf_gen_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_traf_gen_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_traf_gen_nbr_intrpt_proc (AmsT_Neighbor_Data* PRG_ARG_UNUSED (ndata_ptr), 
	AmsT_Neighbor_Desc* ndesc_ptr, void* PRG_ARG_UNUSED (state_ptr))
	{
	AmsT_Neighbor_Verify_Desc	vdesc;

	/** This procedure handles a neighbor notification event in an AMS	**/
	/** traf gen specific manner.  It determines the neighbor's object	**/
	/** ID and type, and verifies that there are a correct number of 	**/
	/** interconnections.												**/
	FIN (ams_traf_gen_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. 									*/
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_CALL_CONTROL:
			{
			/* Build the verify desc data structure. 					*/
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &call_control_module_id;
			vdesc.mod_name 		= "AMS Traffic Generator";
			vdesc.nbr_name 		= "Call Control";
			vdesc.nbr_type 		= AMSC_MTYPE_CALL_CONTROL;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= OPC_NIL; 
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_call_control_stream_index;

			/* Verify that the neighbor has the correct					*/
			/* characteristics.											*/
			ams_neighbor_verify (&vdesc);
			
			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification.				*/
			/* Issue error message.										*/
			op_sim_end ("Process received a neighbor notification from a module",
				"of an unexpected type.  Simulation terminated.", OPC_NIL, OPC_NIL);

			break;
			}
		}

	FOUT;
	}

static void
ams_traf_gen_spurious_signal_handle (void)
	{
	Ici*					if_iciptr;
	AtmT_Connection_Handle	incoming_conn_handle = AMSC_CONN_HANDLE_NIL;
	int						primitive;
	Packet*					pkptr;

	/* This procedure handles spurious interrupts.						*/
	/* Only three types of spurious interrupts can be accepted.  All	*/
	/* others must result in an op_sim_end ().  These three				*/
	/* interrupts are:													*/
	/*	1.  A ESTAB Ind.											*/
	/*	2.  A RELEASE Con.											*/
	/*	3.  A packet arrival.											*/
	FIN (ams_traf_gen_spurious_signal_handle ());

	if (SIGNAL)
		{
		/* This is a signal from the AAL.								*/

		/* Obtain the ICI pointer.										*/
		if_iciptr = op_intrpt_ici ();
	
		/* Obtain the primitive from the ICI.							*/
		op_ici_attr_get (if_iciptr, "primitive", &primitive);
	
		/* Obtain the 'connection handle' from the ICI.				*/
		op_ici_attr_get (if_iciptr, "atm conn handle", &incoming_conn_handle);
	
		/* Switch on the 'primitive'.	*/
		switch (primitive)
			{
			case AMSC_SETUP_Ind:
				{
				/* This is an 'establish indication'.		*/
	
				if (LTRACE_ACTIVE)
					{
				   	op_prg_odb_print_major (pid_string, "Received spurious  SETUP Request signal.", 
						"Call not accepted.", "Sending RELEASE Request signal.", OPC_NIL);
					}

				/* Make a release request					*/
				ams_atm_conn_teardown (incoming_conn_handle);	
				break;
				}
	
			case AMSC_RELEASE_Con:
				{
				/* This is a 'release confirm' from the AAL.			*/
	
				if (LTRACE_ACTIVE)
					{
				   	op_prg_odb_print_major (pid_string, "Received spurious AAL RELEASE Confirm signal.", 
					 	"This is in response to AAL RELEASE Request terminating spurious connection.", OPC_NIL);
					}
	
				/* This is a response to our earlier 'release			*/
				/* request' which was a response to the					*/
				/* spurious 'estab indication'.							*/
				ams_atm_conn_handle_destroy (incoming_conn_handle);
	
				break;
				}
	
			default:
				{
				/* This is some other completely unexpected				*/
				/* signal.  Issue error message and terminate			*/
				/* simulation.											*/
				op_sim_end ("Received unexpected signal.", "", "", "");
				}
			}
		}
	else if (op_intrpt_type () == OPC_INTRPT_STRM)
		{
		/* This is a spurious packet arrival.  The ams_traf_gen		*/
		/* just destroys this packet.								*/
		if (LTRACE_ACTIVE)
			{
		   	op_prg_odb_print_major (pid_string, "Received spurious DATA packet.", 
			 	"Destroying the packet.", OPC_NIL);
			}
		
		/* Get the packet fromt the stream and destroy it.			*/
		pkptr = op_pk_get (op_intrpt_strm ());
		op_pk_destroy (pkptr);
		}
	else
		{
		/* This is some other completely unexpected				*/
		/* interrupt.  Issue error message and terminate		*/
		/* simulation.											*/
		op_sim_end ("Received unexpected interrupt.", "", "", "");
		}
	
	FOUT;
	}

static int
ams_traf_gen_aal_type_check (Objid source_conf_id, int* status)
	{
	Objid				params_id;
	int					AAL_selected = OPC_FALSE;
	int					aal5_status ;
	Objid				comp_attrib_id;
	Objid				aaltype_attrib_id;
	Objid				aaltype_params_id;
	int					subtype;
	int					AAL_type;
	double				max_bit_rate;
	int					MID_range;
	int					sscop_status;
		
	/** This function obtains the necessary AAL parameters **/
	/** and verifies that the correct type is selected	   **/
	FIN (ams_traf_gen_aal_type_check (source_conf_id, status));

	/* obtain the id of the compound attribute where the AAL parameters */
	/* are set.															*/
	op_ima_obj_attr_get(source_conf_id, "AAL Parameters", &params_id);
	comp_attrib_id = op_topo_child (params_id, OPC_OBJTYPE_GENERIC, 0);

	/* Get the compound attribute id of AAL 1 parameters as we do not*/
	/* know the selected AAL type we would go through all the AAL 	   */
	/*  to see which one is selected								   */
	op_ima_obj_attr_get(comp_attrib_id, "AAL 1", &aaltype_params_id);
	aaltype_attrib_id = op_topo_child (aaltype_params_id, OPC_OBJTYPE_GENERIC, 0);

	/* Using/Not using af AAL1 has been deamrked by the 				*/
	/* value of Traffic Subtype so check its value 						*/
	if( op_ima_obj_attr_get(aaltype_attrib_id, "Traffic Subtype", &subtype) == OPC_COMPCODE_FAILURE )
		ams_traf_gen_error("Unable to extract AAL 1 parameters" ,OPC_NIL, OPC_NIL);
	else if (subtype >= 0)
		{
		AAL_type = 1;
		AAL_selected = OPC_TRUE;
		*status = OPC_FALSE;
		}

	/* Demarkation between using and not using AAL2 is by 				*/
	/* the Peak Cell Rate. Trap multiple AAL selections   				*/
	op_ima_obj_attr_get(comp_attrib_id, "AAL 2", &aaltype_params_id);
	aaltype_attrib_id = op_topo_child (aaltype_params_id, OPC_OBJTYPE_GENERIC, 0);

	if( op_ima_obj_attr_get(aaltype_attrib_id, "Peak Cell Rate", &max_bit_rate)
		 == OPC_COMPCODE_FAILURE)
		ams_traf_gen_error("Unable to extract AAL 2 parameters" ,OPC_NIL, OPC_NIL);
	else if (max_bit_rate > 0.0)
		{
		AAL_type = 2;
		*status = OPC_FALSE;
		if (AAL_selected == OPC_TRUE)
			ams_traf_gen_error("multiple AALs selected " ,OPC_NIL, OPC_NIL);
		else
			AAL_selected = OPC_TRUE;
		}

	/* Demarkation between using and not using AAL34 is by  			*/
	/* the value of MID_range. Trap multiple AAL selections 			*/
	op_ima_obj_attr_get(comp_attrib_id, "AAL 34", &aaltype_params_id);
	aaltype_attrib_id = op_topo_child (aaltype_params_id, OPC_OBJTYPE_GENERIC, 0);

	if( op_ima_obj_attr_get(aaltype_attrib_id, "MID range", &MID_range) == OPC_COMPCODE_FAILURE )
		ams_traf_gen_error("Unable to extract AAL 34 parameters" ,OPC_NIL, OPC_NIL);
	else if ( MID_range > 0 )
		{
		AAL_type = 34;
		*status = OPC_FALSE;
		if (AAL_selected == OPC_TRUE)
			ams_traf_gen_error("multiple AALs selected " ,OPC_NIL, OPC_NIL);
		else
			AAL_selected = OPC_TRUE;
		}

	/* Demarkation between using and not using AAL5 is by the 			*/
	/* boolean  aal5_status. Trap multiple AAL selections    			*/
	op_ima_obj_attr_get(comp_attrib_id, "AAL 5", &aaltype_params_id);
	aaltype_attrib_id = op_topo_child (aaltype_params_id, OPC_OBJTYPE_GENERIC, 0);

	if( op_ima_obj_attr_get(aaltype_attrib_id, "aal 5 status", &aal5_status) 
		== OPC_COMPCODE_FAILURE )
		ams_traf_gen_error("Unable to extract AAL 5 parameters" ,OPC_NIL, OPC_NIL); 
	else if(aal5_status == OPC_TRUE)
		{
		AAL_type = 5;
		if (AAL_selected == OPC_TRUE)
			ams_traf_gen_error("multiple AALs selected " ,OPC_NIL, OPC_NIL);
		else
			AAL_selected = OPC_TRUE;

		/* Also obtain the status of SSCOP. If a reliable channel is	*/
		/* required SSCOP will be turned ON.							*/
		op_ima_obj_attr_get(aaltype_attrib_id, "SSCOP Status", &sscop_status);
		*status = sscop_status;
		}

	/* There has to be atleast one AAL type selected. Trap   			*/ 
	/* this error condition too 										*/
	if(AAL_selected == OPC_FALSE)
		ams_traf_gen_error("Invalid AAL selection or No AAL type selected" ,OPC_NIL, OPC_NIL);

	FRET (AAL_type);
	}

static void
ams_traf_gen_obtain_arrival_parameters (AmsT_Traf_Gen_Parms* traf_gen_parms_ptr, 
	Objid arr_parm_id)
	{
	char				pkt_intarr_time_str [256];
	char				call_duration_str [256];
	Objid				child_id;
	char				packet_size_str [256];
	char				tx_size_str [256];
	char				call_intarrival_time_str [256];
	char				temp_str [128] = "Call Only Mode";

	/** Obtain traffic arrival parameters. These parameters	**/
	/** determine exactly how the application generates		**/
	/** traffic as opposed to the traffic contract numbers	**/
	/** that an application actually requests				**/
	FIN (ams_traf_gen_obtain_arrival_parameters (AmsT_Traf_Gen_Parms*, Objid));

	/* Obtain the attribute values for the packet arrival				*/
	/* rate, size, wait time between calls, call duration, and			*/
	/* destination address.  These values are process attributes.		*/
	child_id = op_topo_child (arr_parm_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "Packet Interarrival Time", pkt_intarr_time_str);
	op_ima_obj_attr_get (child_id, "Packet Size", packet_size_str);
	op_ima_obj_attr_get (child_id, "Call Duration", call_duration_str);
	op_ima_obj_attr_get (child_id, "Transmission Size", tx_size_str);
	op_ima_obj_attr_get (child_id, "Call Interarrival Time", call_intarrival_time_str);

	/* Check if the Packet Interarrival Time is set to "Call Only Mode" */
	if (!strcmp (pkt_intarr_time_str, temp_str))
		{
		traf_gen_parms_ptr->intarrival_dist_ptr = OPC_NIL;
		}
	else
		{
		traf_gen_parms_ptr->intarrival_dist_ptr = 
			oms_dist_load_from_string (pkt_intarr_time_str);
		}

	/* Load the packet size and call interarrival distributions	*/
	traf_gen_parms_ptr->pkt_size_dsptr = oms_dist_load_from_string (packet_size_str);
	traf_gen_parms_ptr->call_intarrival_distptr = 
		oms_dist_load_from_string (call_intarrival_time_str);
	traf_gen_parms_ptr->call_duration_handle = oms_dist_load_from_string (call_duration_str);
	traf_gen_parms_ptr->transmission_size_handle = oms_dist_load_from_string (tx_size_str);
			
	FOUT;
	}


static void
ams_traf_gen_call_start (void* PRG_ARG_UNUSED (ptr), int count)
	{
	int							src_atm_addr = OPC_INT_UNDEF;
	int							dest_addr = OPC_INT_UNDEF;
	AmsT_Traf_Gen_Conn_Info*	connection_ptr = OPC_NIL;
	AmsT_Traf_Gen_Conn_Info*	conn_info_ptr = OPC_NIL;
	AmsT_Traf_Gen_Parms*		traf_gen_parms_ptr = OPC_NIL;
	Objid						traf_con_comp_id;
	Objid						traf_gen_child_id;
	Objid						child_id;
	int							AAL_type;
	int							sscop_status;
	int							qos_class_type;
	Objid						arr_parm_id;
	char                		category_str [256];
	char						disp_str [128] = "\0";
	
	/** This function checks whether a connection already exists to the	**/
	/** destination and depending on the type of connection that exists	**/
	/** it either sets up a connection or uses that connection to		**/
	/** transfer data.													**/
	FIN (ams_traf_gen_call_start (<args>));
	
	/* Parse the count-th row of Traffic Generation Parameters attribute */
	traf_gen_child_id = op_topo_child (comp_id, OPC_OBJTYPE_GENERIC, count);
	op_ima_obj_attr_get (traf_gen_child_id, "Destination Address", &dest_addr);
	op_ima_obj_attr_get (traf_gen_child_id, "Arrival Parameters", &arr_parm_id);
	op_ima_obj_attr_get (traf_gen_child_id, "Traffic Contract", &traf_con_comp_id);
	child_id = op_topo_child (traf_con_comp_id, OPC_OBJTYPE_GENERIC, 0);
    op_ima_obj_attr_get (child_id, "Category", category_str);
 
	/* --- Obtain the criteria for creating an ATM connection --- 	*/
	
    /* Convert the category string to a qos class index 			*/
    ams_qos_class_char_to_index_convert (category_str, &qos_class_type);
	
	/* Obtain the Calling Party ATM Adress from the process registry*/
	/* Not checking for failure condition here.						*/
	ams_atm_obtain_atm_address (op_topo_parent(my_id), &src_atm_addr);
	
	/* Get the destination address.									*/
	dest_addr = ams_traf_gen_dest_addr_select (src_atm_addr, dest_addr);
	
	/* Get the AAL type of the call	*/
	AAL_type = ams_traf_gen_aal_type_check (traf_gen_child_id, &sscop_status);
	
	if (LTRACE_ACTIVE)
		{
		sprintf (disp_str, "Opening a connection to destination %d", dest_addr);
		op_prg_odb_print_major (disp_str, OPC_NIL);
		}
	
	/* Search the list of connection to check whether a connection		*/
	/* exists to the destination that matches the criteria.				*/
	connection_ptr = ams_traf_gen_connection_find (src_atm_addr, dest_addr, qos_class_type, AAL_type);
	
   
	if ((connection_ptr != OPC_NIL) && (connection_ptr->status_free == OPC_TRUE))
		{
		if ((connection_ptr->conn_type == AtmC_Conn_Type_SPVC) || (connection_ptr->conn_type == AtmC_Conn_Type_PVC))
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major ("Found PVC to destination which is free.", OPC_NIL);
				}
			
			traf_gen_parms_ptr = (AmsT_Traf_Gen_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Gen_Parms));
			
			/* Obtain the necessary traffic arrival parameters			*/
			ams_traf_gen_obtain_arrival_parameters (traf_gen_parms_ptr, arr_parm_id);
			
			connection_ptr->traffic_gen_parms_ptr = traf_gen_parms_ptr;
			connection_ptr->status_free = OPC_FALSE;
			connection_ptr->established = OPC_TRUE;
			connection_ptr->row_num = count;
			
			/* A PVC exists to the destination. Schedule an interrupt	*/
			/* to start packet transmission.							*/
			if (connection_ptr->traffic_gen_parms_ptr->intarrival_dist_ptr != OPC_NIL)
				{
				/* Set the transmission size for this call	*/
				connection_ptr->traffic_gen_parms_ptr->transmission_size = 
								oms_dist_outcome (connection_ptr->traffic_gen_parms_ptr->transmission_size_handle);
				
				/* Check if we are in the Call Only Mode. If so, do	*/
				/* not send any data.								*/
				connection_ptr->next_pkt_handle = op_intrpt_schedule_call (op_sim_time () + 
													oms_dist_outcome (connection_ptr->traffic_gen_parms_ptr->intarrival_dist_ptr), 
																	  AMSC_TGEN_DATA_GEN, ams_traf_gen_send_data, connection_ptr);
				}
			
			/* Schedule the call end event	*/
			connection_ptr->call_end_handle = op_intrpt_schedule_call (op_sim_time () +
													oms_dist_outcome (connection_ptr->traffic_gen_parms_ptr->call_duration_handle), 
																	  AMSC_TGEN_CALL_END, ams_traf_gen_call_end, connection_ptr);
			}
		else
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major ("Found PVP to destination. Setting up a VC in the PVP", OPC_NIL);
				}
			
			/* A PVP exists to the destination. Setup a VC in the PVP	*/
			traf_gen_parms_ptr 	= (AmsT_Traf_Gen_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Gen_Parms));
			conn_info_ptr 		= (AmsT_Traf_Gen_Conn_Info*) op_prg_mem_alloc (sizeof (AmsT_Traf_Gen_Conn_Info));
			
			/* Obtain the necessary traffic arrival parameters			*/
			ams_traf_gen_obtain_arrival_parameters (traf_gen_parms_ptr, arr_parm_id);
			
			conn_info_ptr->traffic_gen_parms_ptr = traf_gen_parms_ptr;
			conn_info_ptr->status_free = OPC_FALSE;
			conn_info_ptr->established = OPC_FALSE;
			conn_info_ptr->dest_addr = dest_addr;
			conn_info_ptr->conn_reference = conn_ref;
			conn_ref++;
			conn_info_ptr->conn_type = AtmC_Conn_Type_SVC;
			conn_info_ptr->row_num = count;

			ams_traf_gen_create_conn (conn_info_ptr, connection_ptr, 
				dest_addr, src_atm_addr, count);
			}
		
		if (LTRACE_CALL_INFO_PRINT)
			{
			/* Print the call information if requested	*/
			ams_traf_gen_call_info_print ();
			}
		}
	else
		{
		/* No PVP or PVC exists to the destination. Set up an SVC	*/
		traf_gen_parms_ptr = (AmsT_Traf_Gen_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Gen_Parms));
		conn_info_ptr = (AmsT_Traf_Gen_Conn_Info*) op_prg_mem_alloc (sizeof (AmsT_Traf_Gen_Conn_Info));
		
		/* Obtain the necessary traffic arrival parameters			*/
		ams_traf_gen_obtain_arrival_parameters (traf_gen_parms_ptr, arr_parm_id);

		conn_info_ptr->traffic_gen_parms_ptr = traf_gen_parms_ptr;
		conn_info_ptr->established = OPC_FALSE;

		conn_info_ptr->dest_addr = dest_addr;
		conn_info_ptr->conn_reference = conn_ref;
		conn_ref++;
		conn_info_ptr->conn_type = AtmC_Conn_Type_SVC;
		conn_info_ptr->row_num = count;

		if (LTRACE_ACTIVE)
			{
			sprintf (disp_str, "Trying to establish connection with conn_ref %d", conn_info_ptr->conn_reference);
			op_prg_odb_print_major ("Setting up SVC to destination", disp_str, OPC_NIL);
			}
		
		ams_traf_gen_create_conn (conn_info_ptr, connection_ptr, 
			dest_addr, src_atm_addr, count);
		}
	
	FOUT;
	}	
	
static void
ams_traf_gen_connection_remove (int connection_ref)
	{
	int							size = OPC_INT_UNDEF, i;
	AmsT_Traf_Gen_Conn_Info*	connection_ptr = OPC_NIL;
	char						disp_str [128];
	
	/** Function to remove connection identified by a connection reference **/
	FIN (ams_traf_gen_connection_find_ref (int));
	
	if (conn_list != OPC_NIL)
		{
		size = op_prg_list_size (conn_list);
	
		for (i= 0; i < size; i++)
			{
			connection_ptr = (AmsT_Traf_Gen_Conn_Info *) op_prg_list_access (conn_list, i);
		
			if (connection_ptr->conn_reference == connection_ref)
				{
				op_prg_list_remove (conn_list, i);

		
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_str, "Removing Call with call ref %d from call list", 
								 connection_ptr->conn_reference);
					op_prg_odb_print_major (disp_str, OPC_NIL);
					}
				
				break;
				}
			}
		}
	FOUT;
	}
	
static AmsT_Traf_Gen_Conn_Info *
ams_traf_gen_connection_find (int src_addr, int dest_addr, int qos_class_type, int aal_type)
	{
	int							size = OPC_INT_UNDEF, i;
	AmsT_Traf_Gen_Conn_Info*	connection_ptr = OPC_NIL;
	AtmT_Connection_Handle		tmp_atm_conn_handle;
	int							conn_aal_type, conn_dest_addr, conn_qos_class;
	int							conn_src_addr;
	
	FIN (ams_traf_gen_connection_find (src_atm_addr, dest_addr, qos_class_type, AAL_type));

	/* Scan the list of connection structures maintained by this module */
	if (conn_list != OPC_NIL)
		{
		size = op_prg_list_size (conn_list);
		
		for (i = 0; i < size; i++)
			{
			connection_ptr = (AmsT_Traf_Gen_Conn_Info*) op_prg_list_access (conn_list, i);
			
			if ((connection_ptr->dest_addr == dest_addr) && 
				(connection_ptr->atm_conn_handle->qos_class == qos_class_type) &&
				(connection_ptr->aal_type == aal_type) && (connection_ptr->status_free == OPC_TRUE))
				{			
				/* Found a matching connection structure */
				FRET (connection_ptr);
				}
			}
		}

	/* If there are no connections, search the list of connection handles	*/
	/* maintained by call control and create connection structure for it.	*/
	if (spvx_conn_handle_lptr != OPC_NIL)
		{
		size = op_prg_list_size (spvx_conn_handle_lptr);
		
		for (i = 0; i < size; i++)
			{
			/* Obtain reference to a connection handle in the spvx conn list */
			tmp_atm_conn_handle = (AtmT_Connection_Handle) 
									op_prg_list_access (spvx_conn_handle_lptr, i);
		
			/* Obtain connection parameters of an existing SPVX	*/
			ams_atm_conn_param_get (tmp_atm_conn_handle, AMSC_CONN_PARAM_AAL_TYPE,
								&conn_aal_type);
			ams_atm_conn_param_get (tmp_atm_conn_handle, AMSC_CONN_PARAM_CALLED_PARTY_ADDR,
								&conn_dest_addr);		
			ams_atm_conn_param_get (tmp_atm_conn_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR,
								&conn_src_addr);					
			ams_atm_conn_param_get (tmp_atm_conn_handle, AMSC_CONN_PARAM_QOS_CLASS,
								&conn_qos_class);

			/* Check if all criteria are met for a selected SPVX	*/
			if ((SPVX_ORIG_NODE || SPVX_DEST_NODE) && 
				(conn_qos_class == qos_class_type) &&
				(conn_aal_type  == aal_type))
				{
				/* Create a connection structure for the SPVX connection handle */
				connection_ptr = ams_traf_gen_spvx_conn_configure (tmp_atm_conn_handle, 
																	conn_dest_addr, conn_aal_type);
				
				/* Found a SPVX to support the call */
				FRET (connection_ptr);
													
				}
			}
		}
	
	FRET (OPC_NIL);
	}

static AmsT_Traf_Gen_Conn_Info*
ams_traf_gen_spvx_conn_configure (AtmT_Connection_Handle spvx_conn_handle, int dest_addr, int aal_type)
	{
	AmsT_Traf_Gen_Conn_Info* 		conn_ptr = OPC_NIL;	
	Ici*							ams_traf_src_iciptr = OPC_NIL;
	
	/** This function is used to create connection structures for an SPVX **/
	FIN (ams_traf_gen_spvx_conn_configure (<args>));
	
	/* Allocate memory for connection structure and initialize the same */
	conn_ptr = (AmsT_Traf_Gen_Conn_Info*) op_prg_mem_alloc (sizeof (AmsT_Traf_Gen_Conn_Info));
	
	if (conn_ptr == OPC_NIL)
		ams_traf_gen_error ("Unable to allocate memory for connection structure",
							OPC_NIL, OPC_NIL);
	
    /* Initialize the parameters of the connection structure */
	conn_ptr->dest_addr 		= dest_addr;	
	conn_ptr->status_free 		= OPC_TRUE;
	conn_ptr->established 		= OPC_FALSE;
	conn_ptr->conn_reference 	= conn_ref++;
	conn_ptr->aal_type 			= aal_type;	
	conn_ptr->atm_conn_handle 	= spvx_conn_handle;
	
	ams_traf_src_iciptr = op_ici_create ("ams_traf_src_handle");
	op_ici_attr_set (ams_traf_src_iciptr, "session ID", conn_ptr);

	/* Register this module as a client to the selected connection handle */
	ams_atm_conn_client_register (spvx_conn_handle, nbr_data_ptr);
			
	/* Obtain the deletion time for the SPVX and set it in the connection structure */
	ams_atm_conn_param_get (spvx_conn_handle, AMSC_CONN_INFO_SPVX_DEL_TIME, 
							&conn_ptr->spvx_call_end_time);

	/* Obtain the connection type and set it in the connection structure */	
	ams_atm_conn_param_get (spvx_conn_handle, AMSC_CONN_PARAM_CONN_TYPE,
							&conn_ptr->conn_type);	

	/* Store this connection structure in a list */	
	op_prg_list_insert (conn_list, conn_ptr, OPC_LISTPOS_HEAD);
	
	/* Set the ICI that contains the session info as            */
	/* application layer  handle.                               */
	ams_atm_conn_param_set (spvx_conn_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE,
							ams_traf_src_iciptr);		

	FRET (conn_ptr);
	}


static void
ams_traf_gen_create_conn (AmsT_Traf_Gen_Conn_Info* conn_info_ptr,  
	AmsT_Traf_Gen_Conn_Info* connection_ptr, int dest_addr, int src_atm_addr, int count)
	{
	AmsT_Traf_Parms* 			traf_parms_ptr = OPC_NIL;
	AmsT_QoS_Parms*				qos_parms_ptr = OPC_NIL;
	int							qos_class = OPC_INT_UNDEF;
	int							AAL_type = OPC_INT_UNDEF;
	AmsT_Traf_Contract*			traf_con_ptr = OPC_NIL;
	Ici*						ams_traf_src_iciptr = OPC_NIL;
	Ici*						aal_parms_iciptr = OPC_NIL;	
	int							subtype = OPC_INT_UNDEF;
	Objid						aaltype_params_id;
	Objid						aaltype_attrib_id;
	double						max_bit_rate;
	int							MID_range = OPC_INT_UNDEF;
	int							sscop_status = OPC_FALSE;
	Objid						comp_attrib_id;
	Objid						traf_con_comp_id;
	Objid						traf_gen_child_id;
	Objid						aal_parms_id;
	AtmT_Connection_Handle		atm_connection_handle;
	AtmT_Connection_Handle		pvp_atm_conn_handle;
	int							vpi_value;
	
	/** This function creates a connection handle and sends a remote	**/
	/** interrupt to the signaling module to setup a connection			**/
	FIN (ams_traf_gen_create_conn (<args>));
	
	/* Parse the compound attribute that contains the traffic	*/
	/* contract information										*/
	traf_parms_ptr = (AmsT_Traf_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));
	qos_parms_ptr = (AmsT_QoS_Parms*) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
	
	traf_gen_child_id = op_topo_child (comp_id, OPC_OBJTYPE_GENERIC, count);
	op_ima_obj_attr_get (traf_gen_child_id, "Traffic Contract", &traf_con_comp_id);
	op_ima_obj_attr_get (traf_gen_child_id, "AAL Parameters", &aal_parms_id);
	comp_attrib_id = op_topo_child (aal_parms_id, OPC_OBJTYPE_GENERIC, 0);
	
	ams_tm_traffic_contract_parse (traf_con_comp_id, traf_parms_ptr, qos_parms_ptr, &qos_class);
	
	/* Create a traffic contract from the above parameters		*/
	traf_con_ptr = (AmsT_Traf_Contract*) ams_tm_traffic_contract_create (traf_parms_ptr);
	if (traf_con_ptr == OPC_NIL)
		ams_traf_gen_error ("Unable to create traffic contract", OPC_NIL, OPC_NIL);

	/* Set the connection type in the traffic contract */
	ams_tm_traffic_contract_pvc_connection_set (traf_con_ptr, AmsC_Conn_PVC_False);
		
	/* Verify the AAL selection	*/
	AAL_type = ams_traf_gen_aal_type_check (traf_gen_child_id, &sscop_status);
	
	conn_info_ptr->aal_type = AAL_type;
			
	ams_traf_src_iciptr = op_ici_create ("ams_traf_src_handle");
		
	op_ici_attr_set (ams_traf_src_iciptr, "session ID", conn_info_ptr);
			
	switch (AAL_type)
		{
		case AMSC_AAL_1:
			{
			/* Create the parameter ICI specific to AAL-1.		*/
			aal_parms_iciptr = op_ici_create ("ams_aal1_parms");
			
			op_ima_obj_attr_get(comp_attrib_id, "AAL 1", &aaltype_params_id);
			aaltype_attrib_id = op_topo_child (aaltype_params_id, OPC_OBJTYPE_GENERIC, 0);


			if (op_ima_obj_attr_get(aaltype_attrib_id, "Traffic Subtype", &subtype) == OPC_COMPCODE_FAILURE ||
				op_ima_obj_attr_get(aaltype_attrib_id, "CBR", &CBR_rate) == OPC_COMPCODE_FAILURE ||
				op_ima_obj_attr_get(aaltype_attrib_id, "SDT block size", &SDT_block_size) == OPC_COMPCODE_FAILURE	||
				op_ima_obj_attr_get(aaltype_attrib_id, "PFC payload size", &PFC_payload_size) == OPC_COMPCODE_FAILURE ||
				op_ima_obj_attr_get(aaltype_attrib_id, "FEC", &FEC_enable) == OPC_COMPCODE_FAILURE)
					{	
					op_prg_odb_print_major("Unable to extract AAL 1 parameters" ,OPC_NIL, OPC_NIL);
					}

			/* Assign parameter values to the AAL-1 ICI.	*/
			op_ici_attr_set (aal_parms_iciptr, "subtype",			subtype);
			op_ici_attr_set (aal_parms_iciptr, "CBR rate",			CBR_rate);
			op_ici_attr_set (aal_parms_iciptr, "SDT block size",	SDT_block_size);
			op_ici_attr_set (aal_parms_iciptr, "PFC payload size",	PFC_payload_size);
			op_ici_attr_set (aal_parms_iciptr, "FEC enable",		FEC_enable);

			break;
			}

		case AMSC_AAL_2:
			{	
			/* Create the parameter ICI specific to AAL-2.		*/
			aal_parms_iciptr = op_ici_create ("ams_aal2_parms");

			op_ima_obj_attr_get(comp_attrib_id, "AAL 2", &aaltype_params_id);
			aaltype_attrib_id = op_topo_child (aaltype_params_id, OPC_OBJTYPE_GENERIC, 0);

			/* Parameter values are hardwired here.				*/
			if ( op_ima_obj_attr_get(aaltype_attrib_id, "Peak Cell Rate",&max_bit_rate) == OPC_COMPCODE_FAILURE)
				{
				op_prg_odb_print_major("Unable to extract max bit rate ",OPC_NIL, OPC_NIL);
				}
				
			/* Assign parameter values to the AAL-2 ICI.	*/
			op_ici_attr_set (aal_parms_iciptr, "max bit rate", max_bit_rate);

			break;
			}

		case AMSC_AAL_34:
			{
			/* Create the parameter ICI specific to AAL-3/4.	*/
			aal_parms_iciptr = op_ici_create ("ams_aal34_parms");
			
			op_ima_obj_attr_get(comp_attrib_id, "AAL 34", &aaltype_params_id);
			aaltype_attrib_id = op_topo_child (aaltype_params_id, OPC_OBJTYPE_GENERIC, 0);
				
			/* Parameter values are hardwired here.				*/
			if ( op_ima_obj_attr_get(aaltype_attrib_id, "MID range",&MID_range) == OPC_COMPCODE_FAILURE)
				{
				op_prg_odb_print_major("Unable to extract MID range",OPC_NIL, OPC_NIL);
				}

			/* Assign parameter values to the AAL-3/4 ICI.		*/
			op_ici_attr_set (aal_parms_iciptr, "MID range", MID_range);

			break;
			}

		case AMSC_AAL_5:
			{
			/* The older version of AAL-5 does not support a	*/
			/* parameter ICI.									*/

			break;
			}
		}
	
		
	/* Obtain a connection handle and register this module as a Client.	*/
	atm_connection_handle = ams_atm_conn_handle_create (nbr_data_ptr);
			
	ams_atm_conn_client_register (atm_connection_handle, nbr_data_ptr);
	
	if ((connection_ptr != OPC_NIL) && 
		((connection_ptr->conn_type == AtmC_Conn_Type_SPVP) || (connection_ptr->conn_type == AtmC_Conn_Type_PVP)))
		{
		pvp_atm_conn_handle = connection_ptr->atm_conn_handle;
		ams_atm_conn_param_get (pvp_atm_conn_handle, AMSC_CONN_PARAM_VPI_VALUE, &vpi_value);
		ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VPI_VALUE, vpi_value);
		}
			
	conn_info_ptr->atm_conn_handle = atm_connection_handle;
	
	op_prg_list_insert (conn_list, conn_info_ptr, OPC_LISTPOS_TAIL);

	/* Set the ICI that contains the session info as 			*/
	/* application layer  handle. 								*/
	ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE,
							ams_traf_src_iciptr);

	/* Set the connection type to be SVC */
	ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SVC);
			
	/* Make a call to the API to create the required ATM connection */
	ams_atm_conn_create (atm_connection_handle, dest_addr, AMSC_AAL_SAP_SINK, src_atm_addr, AAL_type, 
							qos_class, aal_parms_iciptr, traf_con_ptr, ams_qos_parms_copy (qos_parms_ptr), 
							sscop_status);
	
	FOUT;
	}


static int
ams_traf_gen_dest_addr_select (int src_atm_addr, int dest_addr)
	{
	/** This function selects a destination address when the destination	**/
	/** address is set to auto assigned. If a specific address is set, then	**/
	/** that address is returned.											**/
	FIN (ams_traf_gen_dest_addr_select (src_atm_addr, dest_addr));
	
	/************** Destination Address Selection Process ***************/

	/* Get a valid destination if set to Auto Assigned. Else use the 	*/
	/* specified explicit address even if not a valid destination.   	*/
	oms_aa_dest_addr_get_core (oms_aa_handle, &dest_addr, src_atm_addr);
	
	FRET (dest_addr);
	}
	
		

static void
ams_traf_gen_initialize_stats (void)
	{
	/** This function initializes statistic handles	**/
	/** and the counters necessary for collecting	**/
	/** statistics during runtime					**/
	FIN (ams_traf_gen_initialize_stats ());
	
	/* Register all the necessary statistics			*/
	actual_load_bits_handle = op_stat_reg ("ATM.Load (bits)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	actual_load_pkts_handle = op_stat_reg ("ATM.Load (pkts)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	actual_load_bps_handle = op_stat_reg ("ATM.Load (bits/sec)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	actual_load_pps_handle = op_stat_reg ("ATM.Load (pkts/sec)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	delay_handle	= op_stat_reg ("ATM.Delay (secs) -->",
		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	delay_variance_handle = op_stat_reg ("ATM.Delay Variance (secs) -->",
		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	global_actual_load_bits_handle = op_stat_reg ("ATM.Load (bits)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	global_actual_load_pkts_handle = op_stat_reg ("ATM.Load (pkts)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	global_actual_load_bps_handle = op_stat_reg ("ATM.Load (bits/sec)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	global_actual_load_pps_handle = op_stat_reg ("ATM.Load (pkts/sec)", 
		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);

	/* Also initialize the handle from the stat package	*/
	delay_stat_data_ptr = oms_stat_info_create ();
	oms_stat_data_init (delay_stat_data_ptr);

	FOUT;
	}

static void
ams_traf_gen_send_data (void* conn_ptr1, int PRG_ARG_UNUSED (code))
	{
	Packet*						pkptr;

	double						pkt_size_bits_dbl;
	double						transmission_size_bits_dbl;
	AmsT_Traf_Gen_Conn_Info* 	conn_ptr;
	
	/** This functions sends a packet of the specified size and schedules the	**/
	/** next packet arrival.													**/
	FIN (ams_traf_gen_send_data (conn_ptr));
	
	/* Initialize the parameter. */
	conn_ptr = (AmsT_Traf_Gen_Conn_Info*) conn_ptr1;
	
	pkt_size_bits_dbl = oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->pkt_size_dsptr) * 8;
	transmission_size_bits_dbl =  (conn_ptr->traffic_gen_parms_ptr->transmission_size * 8 * 1000000);
	
	/* The transmission size is limited to a maximum value to prevent overflow.	*/
	if (transmission_size_bits_dbl > MAXIMUM_TRANSMISSION_SIZE_BITS)
		transmission_size_bits_dbl = MAXIMUM_TRANSMISSION_SIZE_BITS;

	/* Packet size is also limited (to 1 mega byte) to prevent overflow.	*/
	if (pkt_size_bits_dbl > MAXIMUM_PKT_SIZE_BITS)
		pkt_size_bits_dbl = MAXIMUM_PKT_SIZE_BITS;
	
	/* Check if the packet size will not exceed the total transmission */
	if ((conn_ptr->traffic_gen_parms_ptr->total_pkt_size + pkt_size_bits_dbl) <= transmission_size_bits_dbl)
		{
		/* Create a data packet and send it to the AAL. 				*/
		pkptr = op_pk_create ((OpT_Packet_Size) pkt_size_bits_dbl);

		/* The delay can be computed only at the sink. So send the		*/
		/* stat handle for the delay and delay variation and the 		*/
		/* stat data ptr (oms_stat_data) to the other side in the pkt	*/
		op_pk_fd_set (pkptr, 0, OPC_FIELD_TYPE_STRUCT, &delay_handle, 0, 
							ams_support_null_copy_proc, ams_support_null_dealloc_proc, 0);
		op_pk_fd_set (pkptr, 1, OPC_FIELD_TYPE_STRUCT, &delay_variance_handle, 0, 
							ams_support_null_copy_proc, ams_support_null_dealloc_proc, 0);
		op_pk_fd_set (pkptr, 2, OPC_FIELD_TYPE_STRUCT, delay_stat_data_ptr, 0, 
							ams_support_null_copy_proc, ams_support_null_dealloc_proc, 0);

		/* Send the packet  										*/
		ams_atm_conn_data_send (conn_ptr->atm_conn_handle, pkptr);

		/* Update the load statistic									*/
		op_stat_write (actual_load_bits_handle, pkt_size_bits_dbl);
		op_stat_write (actual_load_bps_handle, pkt_size_bits_dbl);
		op_stat_write (actual_load_bps_handle, 0.0);
		op_stat_write (actual_load_pkts_handle, 1);
		op_stat_write (actual_load_pps_handle, 1);
		op_stat_write (actual_load_pps_handle, 0.0);
		op_stat_write (global_actual_load_bits_handle, pkt_size_bits_dbl);
		op_stat_write (global_actual_load_bps_handle, pkt_size_bits_dbl);
		op_stat_write (global_actual_load_bps_handle, 0.0);
		op_stat_write (global_actual_load_pkts_handle, 1);
		op_stat_write (global_actual_load_pps_handle, 1);
		op_stat_write (global_actual_load_pps_handle, 0.0);

		/* Schedule the next arrival. 									*/
		conn_ptr->next_pkt_handle = op_intrpt_schedule_call (op_sim_time () + 
													oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->intarrival_dist_ptr),
													AMSC_TGEN_DATA_GEN, ams_traf_gen_send_data, conn_ptr);

		/* Increment the transmission amount							*/
		conn_ptr->traffic_gen_parms_ptr->total_pkt_size += pkt_size_bits_dbl;
		}
	else
		{
		/* This is a 'generate data' event. 							*/
		if (LTRACE_ACTIVE)
    		op_prg_odb_print_major (pid_string, "End transmission", OPC_NIL);

		}
	
	FOUT;
	}
	

static void
ams_traf_gen_aal1_data_gen (void * conn_ptr1, int PRG_ARG_UNUSED (code))
	{
	Packet*						pkptr;
	AmsT_Traf_Gen_Conn_Info* 	conn_ptr;
	
	/** This function generates AAL1 data	**/
	FIN (ams_traf_gen_aal1_data_gen (<args>));
	
	/* Initialize the parameters. */
	conn_ptr = (AmsT_Traf_Gen_Conn_Info*) conn_ptr1;
	
	/* Create a data packet and send it to the AAL. */
	pkptr = op_pk_create (aal1_pkt_size);

	/* The delay can be computed only at the sink. So send the		*/
	/* stat handle for the delay and delay variation and the 		*/
	/* stat data ptr (oms_stat_data) to the other side in the pkt	*/
	op_pk_fd_set (pkptr, 0, OPC_FIELD_TYPE_STRUCT, &delay_handle, 0, 
						ams_support_null_copy_proc, ams_support_null_dealloc_proc, 0);
	op_pk_fd_set (pkptr, 1, OPC_FIELD_TYPE_STRUCT, &delay_variance_handle, 0, 
						ams_support_null_copy_proc, ams_support_null_dealloc_proc, 0);
	op_pk_fd_set (pkptr, 2, OPC_FIELD_TYPE_STRUCT, delay_stat_data_ptr, 0, 
						ams_support_null_copy_proc, ams_support_null_dealloc_proc, 0);

	/* Send the packet */
	ams_atm_conn_data_send (conn_ptr->atm_conn_handle, pkptr);

	/* Update the load statistic */
	op_stat_write (actual_load_bits_handle, aal1_pkt_size);
	op_stat_write (actual_load_bps_handle, aal1_pkt_size);
	op_stat_write (actual_load_bps_handle, 0.0);
	op_stat_write (actual_load_pkts_handle, 1);
	op_stat_write (actual_load_pps_handle, 1);
	op_stat_write (actual_load_pps_handle, 0.0);
	op_stat_write (global_actual_load_bits_handle, aal1_pkt_size);
	op_stat_write (global_actual_load_bps_handle, aal1_pkt_size);
	op_stat_write (global_actual_load_bps_handle, 0.0);
	op_stat_write (global_actual_load_pkts_handle, 1);
	op_stat_write (global_actual_load_pps_handle, 1);
	op_stat_write (global_actual_load_pps_handle, 0.0);

	/* Schedule the next arrival	*/
	op_intrpt_schedule_call (op_sim_time () + aal1_gen_interval, AMSC_TGEN_DATA_GEN, 
								ams_traf_gen_aal1_data_gen, conn_ptr);
	
	FOUT;
	}

	
static void
ams_traf_gen_call_end (void* conn_ptr1, int code)
	{
	AtmT_Port_Desc*				pdesc_ptr;
	AtmT_VP_Desc*				vp_ptr;
	AtmT_VC_Desc*				vc_ptr;
	int							count;
	int							vc_count;
	Ici*						ams_traf_src_ici_ptr;
	AmsT_Traf_Gen_Conn_Info*	vc_conn_ptr;
	int							vpi_value;
	int							port_index;
	char						disp_str [128] = "\0";
	AmsT_Traf_Gen_Conn_Info* 	conn_ptr;
	
	/** This function tears down a call when it gets a call	**/
	/** interrupt indicating the end of a call.				**/
	FIN (ams_traf_gen_call_end (conn_ptr, code));
	
	/* Initialize parameters. */
	conn_ptr = (AmsT_Traf_Gen_Conn_Info*) conn_ptr1;
	
	/* This is a self interrupt that indicates the end-of-call.		*/
	if (LTRACE_ACTIVE)
		{
    	op_prg_odb_print_major (pid_string, "Initiating call END.", 
					"Sending RELEASE Request signal.", OPC_NIL);
		}

	/* Cancel the current packet arrival interrupt.					*/
	if (conn_ptr->aal_type != 1)
		{
		if (op_ev_valid (conn_ptr->next_pkt_handle) == OPC_TRUE)
			op_ev_cancel (conn_ptr->next_pkt_handle);
		}

	if (conn_ptr->conn_type == AtmC_Conn_Type_SVC)
		{
		/* Send an request for connection teardown      */
		ams_atm_conn_teardown (conn_ptr->atm_conn_handle);
		}
	else if ((conn_ptr->conn_type == AtmC_Conn_Type_SPVC) || (conn_ptr->conn_type == AtmC_Conn_Type_PVC))
		{
		if (code == AMSC_TGEN_CALL_END)
			{
			/* Set the status of this PVC to free			*/
			conn_ptr->status_free = OPC_TRUE;
		
			if (LTRACE_ACTIVE)
				{
				sprintf (disp_str, "Removing Call using PVC with call ref %d", conn_ptr->conn_reference);
				op_prg_odb_print_major (disp_str, OPC_NIL);
				}
			
			if (LTRACE_CALL_INFO_PRINT)
				{
				ams_traf_gen_call_info_print ();
				}
		
			/* This is a PVC connection. Do not tear down the call.	*/
			/* Just schedule the next call.							*/
			op_intrpt_schedule_call (op_sim_time () + 
										oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->call_intarrival_distptr), 
										AMSC_TGEN_CALL_START, ams_traf_gen_call_start, (void*) conn_ptr->row_num);
		
			op_prg_mem_free (conn_ptr->traffic_gen_parms_ptr);
			}
		else if ((code != AMSC_TGEN_CALL_END) && (conn_ptr->conn_type == AtmC_Conn_Type_SPVC))
			{
			/* This is a request for a SPVC teardown			*/
			if (LTRACE_ACTIVE)
				{
				sprintf (disp_str, "Tearing down PVC with call ref %d", conn_ptr->conn_reference);
				op_prg_odb_print_major (disp_str, OPC_NIL);
				}
			
			/* Send an request for connection teardown      */
			ams_atm_conn_teardown (conn_ptr->atm_conn_handle);
			
			/* Cancel both the packet and call end events	*/
			/* for the call that the PVC was carrying		*/
			if (op_ev_valid (conn_ptr->next_pkt_handle) == OPC_TRUE)
				op_ev_cancel (conn_ptr->next_pkt_handle);
			
			if (op_ev_valid (conn_ptr->call_end_handle) == OPC_TRUE)
				op_ev_cancel (conn_ptr->call_end_handle);			
			}
		}
	else if (conn_ptr->conn_type == AtmC_Conn_Type_SPVP)
		{
		/* A SPVP Teardown request has been received. All	*/
		/* VC's within that SPVP also need to be torndown.	*/
		ams_atm_conn_param_get (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_VPI_VALUE, &vpi_value);
		ams_atm_conn_param_get (conn_ptr->atm_conn_handle, AMSC_CONN_PARAM_PORT_VALUE, &port_index);
		
		pdesc_ptr 	= &atm_state_ptr->port_data.port_array [port_index];
		vp_ptr 		= &pdesc_ptr->vp_data.vp_array [vpi_value];
		vc_count 	= vp_ptr->vc_count;
		
		for (count = 0; count < vc_count; count++)
			{
			/* Access each VC within the SPVP	*/
			vc_ptr = vp_ptr->vc_array [count];
			if (vc_ptr->status == AMSC_VC_IN_USE)
				{
				ams_atm_conn_param_get (vc_ptr->connection_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, &ams_traf_src_ici_ptr);
				op_ici_attr_get (ams_traf_src_ici_ptr, "session ID", &vc_conn_ptr);
			
				/* Cancel both the packet and call end events	*/
				/* for the call 								*/
				if (op_ev_valid (vc_conn_ptr->next_pkt_handle) == OPC_TRUE)
					op_ev_cancel (vc_conn_ptr->next_pkt_handle);
			
				if (op_ev_valid (vc_conn_ptr->call_end_handle) == OPC_TRUE)
					op_ev_cancel (vc_conn_ptr->call_end_handle);
			
				/* Send an request for connection teardown of the calls	*/
				ams_atm_conn_teardown (vc_conn_ptr->atm_conn_handle);
				}
			}
		
		/* Send an request for connection teardown of the SPVP	*/
		ams_atm_conn_teardown (conn_ptr->atm_conn_handle);
		}

	FOUT;
	}

static Boolean
ams_traf_self_sink_check (void)
	{
	List			tmp_proc_record_list;
	int				record_list_size;
	
	/** This function determines if this node is capable of **/
	/** acting as a traffic sink too. Nodes like atm_station**/
	/** are capable whereas nodes like atm_uni_src is not.	**/
	FIN (ams_traf_self_sink_check ());
	
	/* Perform the process discovery only once and cache the result.	*/
	if (self_sink_check_done == OPC_FALSE)
		{	
		/* Create a list to store all registered traffic sink processes */
		op_prg_list_init (&tmp_proc_record_list);

		/* Discover all registered ATM Traffic Sink processes */	
		oms_pr_process_discover (OPC_OBJID_INVALID, &tmp_proc_record_list,
				"node objid", OMSC_PR_OBJID,  my_node_id,
				"protocol",	  OMSC_PR_STRING, "atm_traf_sink",
				OPC_NIL);

		/* Obtain the number of registered traffic sink processes */
		record_list_size = op_prg_list_size (&tmp_proc_record_list);

		if (record_list_size > 0)
			{
			/* This node can sink traffic */
			node_is_sink = OPC_TRUE;
		
			/* Clean up entries in the process record list */
			while (record_list_size > 0)
				{
				op_prg_list_remove (&tmp_proc_record_list, OPC_LISTPOS_HEAD);
				record_list_size--;
				}
			}
		else
			{
			/* This node cannot sink traffic */
			node_is_sink = OPC_FALSE;
			}
		
		self_sink_check_done = OPC_TRUE;
		}

	FRET (node_is_sink);
	}

static void
ams_traf_gen_spvx_conn_handle_list_get (void)
	{
	List 			proc_record_handle_list;
	OmsT_Pr_Handle	proc_rec_handle;
	
	/** Function used to discover the list of SPVXs connection handles	**/
	/** registered and maintained by the call control module.			**/
	FIN (ams_traf_gen_spvx_conn_handle_list_get (void));
	
	/* If there is no SVC to the destination, search for an SPVx 	*/
	/* in the list maintained by the call control module.			*/		 
    op_prg_list_init (&proc_record_handle_list);
	
    /* Discover the list of SPVxs maintained by adjacent call control module */
	oms_pr_process_discover (my_id, &proc_record_handle_list,
		"node objid",	OMSC_PR_OBJID,		my_node_id,
		"protocol", 	OMSC_PR_STRING,		AMSC_MOD_PROTO_CALL_CONTROL,
		OPC_NIL); 
		
	if (op_prg_list_size (&proc_record_handle_list) != 1)
		ams_traf_gen_error ("None or more than one call control module attached to Traffic Generator",
						OPC_NIL, OPC_NIL);
	
	proc_rec_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
	
	if (oms_pr_attr_get (proc_rec_handle, 			
			"pvx conn handle list", OMSC_PR_POINTER, &spvx_conn_handle_lptr,
			OPC_NIL) == OPC_COMPCODE_FAILURE)
		ams_traf_gen_error ("Unable to discover SPVx connection handle list", 
						OPC_NIL, OPC_NIL);
			
	/* The only cell in the list has been removed. Nothing else to free.	*/
		   
	FOUT;   
	}


static void
ams_traf_gen_call_info_print (void)
	{
	int							size;
	int							count;
	AmsT_Traf_Gen_Conn_Info*	conn_ptr = OPC_NIL;
	char						disp_str1 [] = "SPVP";
	char						disp_str2 [] = "VC in SPVP";
	char						disp_str3 [] = "SPVC";
	char						disp_str4 [] = "SVC";
	char						disp_str5 [] = "PVC";
	char						disp_str6 [] = "PVP";
	char						disp_str [128];
	char						temp_str1 [] = "Established and Free";
	char 						temp_str2 [] = "Established and In Use";	
	char						temp_str3 [] = "To Be Established";
	char						temp_str [128];
	char						class_string [256];
			
	FIN (ams_traf_gen_call_info_print (void));
	
	size = op_prg_list_size (conn_list);
	
	printf ("\nSOURCE NODE : %s", node_name);
	printf ("\nTime	   	   : %f", op_sim_time ());
	printf ("\nCALL REF #\tVPI\tVCI\tDestination\tType of connection\tQoS Category\tStatus\n");
	printf ("-----------------------------------------------------------------------------------------------\n");
		
	for (count = 0; count < size; count++)
		{
		conn_ptr = (AmsT_Traf_Gen_Conn_Info*) op_prg_list_access (conn_list, count);
		
		/* If the circuit name or description have been set, print them. */
		if ((conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_name != OPC_NIL) &&
			(conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_description != OPC_NIL))
			{
			printf ("Connection :  %s (%s)\n", conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_name,
					conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_description);
			}
		else if (conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_name != OPC_NIL)
			{
			printf ("Connection Name :  %s\n", conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_name);
			}
		else if (conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_description != OPC_NIL)
			{
			printf ("Connection Description :  %s\n", conn_ptr->atm_conn_handle->traffic_contract_ptr->connection_description);
			}
		
		if (conn_ptr->established)
			{
			if (conn_ptr->status_free)
				{
				strcpy (temp_str, temp_str1);
				}
			else
				{
				strcpy (temp_str, temp_str2);
				}
			}
		else
			{
			strcpy (temp_str, temp_str3);
			}
		
		if (conn_ptr->conn_type == AtmC_Conn_Type_SPVP)
			{
			strcpy (disp_str, disp_str1);
			}
		else if ((conn_ptr->conn_type == AtmC_Conn_Type_SVC) && (conn_ptr->atm_conn_handle->vpi_value >= 2))
			{
			strcpy (disp_str, disp_str2);
			}
		else if (conn_ptr->conn_type == AtmC_Conn_Type_SPVC)
			{
			strcpy (disp_str, disp_str3);
			}
		else if (conn_ptr->conn_type == AtmC_Conn_Type_PVC)
			{
			strcpy (disp_str, disp_str5);
			}
		else if (conn_ptr->conn_type == AtmC_Conn_Type_PVP)
			{
			strcpy (disp_str, disp_str6);
			}
		else
			{
			strcpy (disp_str, disp_str4);
			}

	switch (conn_ptr->atm_conn_handle->qos_class)
		{
		case 0 : 
			{
			strcpy (class_string , "CBR");
			break;
			}
		
		case 1 : 
			{
			strcpy (class_string , "rt-VBR");
			break;
			}
		
		case 2 : 
			{
			strcpy (class_string , "nrt-VBR");
			break;
			}
		
		case 3 : 
			{
			strcpy (class_string , "ABR");
			break;
			}
		
		case 4 : 
			{
			strcpy (class_string , "UBR");
			break;
			}
		}
		
	printf ("%-16d%-8d%-12d%-19d%-17s%-17s%-25s\n", 
								conn_ptr->conn_reference, conn_ptr->atm_conn_handle->vpi_value, 
								conn_ptr->atm_conn_handle->vci_value, conn_ptr->dest_addr, disp_str, class_string, temp_str);
		}
	
	FOUT;
	}
		

static void
ams_traf_gen_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_traf_gen_error (msg0, msg1, msg2));

	op_sim_end ("Error in traffic selection/generation process: (ams_traf_gen)",
		msg0, msg1, msg2);

	FOUT;
	}

static void
ams_traf_gen_addr_table_handle_get (void)
	{
	List 			proc_record_handle_list;
	OmsT_Pr_Handle	proc_rec_handle;
	
	/** Get a handle to the OMS ATM address table and store it in a SV.	**/
	FIN (ams_traf_gen_addr_table_handle_get (void));
	
    op_prg_list_init (&proc_record_handle_list);
		
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
			"node objid",   OMSC_PR_OBJID,   my_node_id,	
			"protocol",		OMSC_PR_STRING, AMSC_MOD_PROTO_ATM_LAYER,
			OPC_NIL);
		
	if (op_prg_list_size (&proc_record_handle_list) != 1)
		ams_traf_gen_error ("None or more than one ATM module attached to Traffic Generator",
						OPC_NIL, OPC_NIL);
	
	proc_rec_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
	
	if (oms_pr_attr_get (proc_rec_handle, 			
			"address table",	OMSC_PR_POINTER, &oms_aa_handle,
			OPC_NIL) == OPC_COMPCODE_FAILURE)
		ams_traf_gen_error ("Unable to get a handle to auto address table", 
						OPC_NIL, OPC_NIL);
			
	/* The only cell in the list has been removed. Nothing else to free.	*/
		   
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
	void ams_traf_gen_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_traf_gen_v3_init (int * init_block_ptr);
	void _op_ams_traf_gen_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_traf_gen_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_traf_gen_v3_alloc (VosT_Obtype, int);
	void _op_ams_traf_gen_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_traf_gen_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_traf_gen_v3 ());

		{
		/* Temporary Variables */
		int 						count;
		double						start_time;
		int							intrpt_type;
		int							intrpt_code;
		int							primitive;
		Ici*						iciptr;
		AtmT_Connection_Handle		incoming_conn_handle = AMSC_CONN_HANDLE_NIL;
		Ici*						traf_src_handle_iciptr;
		AmsT_Traf_Gen_Conn_Info*	conn_ptr;
		Objid						traf_gen_child_id;
		Objid						arr_parm_id;
		Objid						arr_parm_child_id;
		Packet*						pkptr;
		char						disp_str [128] = "\0";
		OmsT_Dist_Handle			start_time_handle;
		char						start_time_str [256];
		double						aal1_start_time_offset;
		AtmT_AAL1_Mode				aal1_mode;
		double						aal1_cell_rate;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_traf_gen_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "ams_traf_gen_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [INIT enter execs]", state0_enter_exec)
				{
				/* Determine the initial values of the state variables and set up	*/
				/* the initial state of this instantiation of the ams_traf_gen		*/
				/* process.															*/
				
				/* Obtain the object ID of this process' parent module.		*/
				my_id = op_id_self ();
				
				/* Obtain the node ID for convienient access				*/
				my_node_id = op_topo_parent (op_id_self ());
				
				/* Obtain the process model name							*/
				op_ima_obj_attr_get (my_id, "process model", proc_model_name);
				
				op_ima_obj_attr_get (my_node_id, "name", node_name);
				
				/* Create a list that will maintain connection information	*/
				conn_list = op_prg_list_create ();
				
				/* determine whether or not the simulation is in debug mode.*/
				debug_mode = op_sim_debug ();
				
				/* Register this module as a native atm source				*/
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register(
							my_node_id,
							my_id, 
							op_pro_self (), 
							proc_model_name);
				
				/* Register the protocol attribute							*/
				oms_pr_attr_set (own_process_record_handle, 
							"protocol", OMSC_PR_STRING, "native_atm_source", 
							OPC_NIL);
				
				
				/* Initialize the AAL module object ID to NULL value.		*/
				call_control_module_id = OPC_OBJID_NULL;
				
				/* Generate PID display string.								*/
				sprintf (pid_string, "ams_traf_gen PID (%d)", op_pro_id (op_pro_self ()));
				
				/* Obtain and send out neighbor information.				*/
				nbr_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (nbr_data_ptr, AMSC_MTYPE_ATM_CLIENT);
				
				/* Register necessary statistic handles and initialize		*/
				ams_traf_gen_initialize_stats ();
				
				/* Obtain the object ID of the compound attribute that has	*/
				/* the traffic contract information							*/
				op_ima_obj_attr_get (my_id, "ATM Application Parameters", &comp_id);
				
				num_sources = op_topo_child_count (comp_id, OPC_OBJTYPE_GENERIC);
				
				/* Initialize the flag that will be used to cache the value of the sink test.	*/
				self_sink_check_done	= OPC_FALSE;
				node_is_sink			= OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "ams_traf_gen_v3 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "INIT", "config", "tr_1", "ams_traf_gen_v3 [INIT -> config : default / ]")
				/*---------------------------------------------------------*/



			/** state (config) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "config", state1_enter_exec, "ams_traf_gen_v3 [config enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_traf_gen_v3")


			/** state (config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "config", "ams_traf_gen_v3 [config exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [config exit execs]", state1_exit_exec)
				{
				/* Ams_traf_gen expects either a neighbor notification interrupt,	*/
				/* or a spurious signal.											*/
				if (NEIGHBOR_NOTIFY)
					{
					/* This is a 'neighbor notify' signal.							*/
					if (LTRACE_ACTIVE)
						{
				    	op_prg_odb_print_major (pid_string, "Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification.							*/
					ams_neighbor_interrupt_handle (nbr_data_ptr, ams_traf_gen_nbr_intrpt_proc, OPC_NIL);
					}
				else
					{
					/* This is a spurious interrupt.  Handle appropriately.			*/
					ams_traf_gen_spurious_signal_handle ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (config) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [config trans conditions]", state1_trans_conds)
			FSM_INIT_COND (NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("config")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 6, state6_enter_exec, ;, "NOTIFY_COMPLETE", "", "config", "schedule", "tr_549", "ams_traf_gen_v3 [config -> schedule : NOTIFY_COMPLETE / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "config", "config", "tr_0", "ams_traf_gen_v3 [config -> config : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "wait", state2_enter_exec, "ams_traf_gen_v3 [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"ams_traf_gen_v3")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "wait", "ams_traf_gen_v3 [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [wait exit execs]", state2_exit_exec)
				{
				/* Store the interupt type and code					*/
				intrpt_type = op_intrpt_type ();
				intrpt_code	= op_intrpt_code ();
				
				if (SIGNAL)
					{
					/* This is an interface signal from the AAL.	*/
					iciptr = op_intrpt_ici ();
					if (iciptr == OPC_NIL ||
						op_ici_attr_get (iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
						{
						ams_traf_gen_error ("Unable to get signal primitive from ICI.", OPC_NIL, OPC_NIL);
						}
					
					if (op_ici_attr_get (iciptr, "atm conn handle", &incoming_conn_handle) == OPC_COMPCODE_FAILURE)
						{
						ams_traf_gen_error ("Unable to get connection handle from ICI.", OPC_NIL, OPC_NIL);
						}
					
					/* Obtain the conn ptr from the Application layer handle*/
					if (incoming_conn_handle != OPC_NIL)
						ams_atm_conn_param_get (incoming_conn_handle, AMSC_CONN_INFO_APL_LAYER_HANDLE, 
												&traf_src_handle_iciptr);
				
					if (traf_src_handle_iciptr == OPC_NIL) 
						ams_traf_gen_error ("Parsing the incoming connection handle",
									"Unable to obtain valid application layer handle", OPC_NIL);
					
					op_ici_attr_get (traf_src_handle_iciptr, "session ID", &conn_ptr);
				
					if (conn_ptr == OPC_NIL)
						ams_traf_gen_error ("Parsing the incoming application layer handle",
									"Invalid connection structure", OPC_NIL);
					}
				
				else if (op_intrpt_type () == OPC_INTRPT_STRM)
					{
					/* This is a spurious packet arrival.  The ams_traf_gen		*/
					/* just destroys this packet.								*/
					if (LTRACE_ACTIVE)
						{
					   	op_prg_odb_print_major (pid_string, "Received spurious DATA packet.", 
						 	"Destroying the packet.", OPC_NIL);
						}
					
					/* Get the packet from the stream and destroy it.			*/
					pkptr = op_pk_get (op_intrpt_strm ());
					op_pk_destroy (pkptr);
					}
				else
					{
					/* This is some other completely unexpected				*/
					/* interrupt.  Issue error message and terminate		*/
					/* simulation.											*/
					op_sim_end ("Received unexpected interrupt.", "", "", "");
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [wait trans conditions]", state2_trans_conds)
			FSM_INIT_COND (REL_CON)
			FSM_TEST_COND (REL_IND)
			FSM_TEST_COND (EST_CON)
			FSM_TEST_COND (REL_REQ)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "REL_CON", "", "wait", "Rel_Con", "tr_518", "ams_traf_gen_v3 [wait -> Rel_Con : REL_CON / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "REL_IND", "", "wait", "Rel_Ind", "tr_520", "ams_traf_gen_v3 [wait -> Rel_Ind : REL_IND / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "EST_CON", "", "wait", "Est_Con", "tr_522", "ams_traf_gen_v3 [wait -> Est_Con : EST_CON / ]")
				FSM_CASE_TRANSIT (3, 7, state7_enter_exec, ;, "REL_REQ", "", "wait", "Rel_Req", "tr_552", "ams_traf_gen_v3 [wait -> Rel_Req : REL_REQ / ]")
				FSM_CASE_TRANSIT (4, 2, state2_enter_exec, ;, "default", "", "wait", "wait", "tr_536", "ams_traf_gen_v3 [wait -> wait : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Est_Con) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "Est_Con", state3_enter_exec, "ams_traf_gen_v3 [Est_Con enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [Est_Con enter execs]", state3_enter_exec)
				{
				/* The signal is an AAL ESTABLISH Confirm signal.		*/
				/* The connection has been established.					*/
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_str, "Connection established for call with call ref %d", conn_ptr->conn_reference);
					op_prg_odb_print_major (pid_string, "Received SETUP Confirm signal.", 
											disp_str, OPC_NIL);
					}
				
				/* Set the status of the call to established	*/
				conn_ptr->established = OPC_TRUE;
				
				if (LTRACE_CALL_INFO_PRINT)
					{
					/* Print the call information if requested	*/
					ams_traf_gen_call_info_print ();
					}
				
				/* Do not use the traffic generation parameters for 	*/
				/* packet generation for AAL1. Use the AAL1 parameters	*/
				if (conn_ptr->aal_type != 1)
					{
					/* If a call had originated an SVC, schedule call end	*/
					if (conn_ptr->conn_type == AtmC_Conn_Type_SVC)
						{
						/* Schedule the call end event.							*/
						conn_ptr->call_end_handle = op_intrpt_schedule_call (op_sim_time () + oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->call_duration_handle), 
																			AMSC_TGEN_CALL_END, ams_traf_gen_call_end, (void*) conn_ptr);
					
						/* Schedule the next arrival.						*/
						/* Check if we are in the Call Only Mode. If so, do	*/
						/* not send any data.								*/
						if (conn_ptr->traffic_gen_parms_ptr->intarrival_dist_ptr != OPC_NIL)
							{
							/* Set the transmission size for this call	*/
							conn_ptr->traffic_gen_parms_ptr->transmission_size = oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->transmission_size_handle);
							
							conn_ptr->next_pkt_handle = op_intrpt_schedule_call (op_sim_time () + 
												oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->intarrival_dist_ptr), AMSC_TGEN_DATA_GEN, 
												ams_traf_gen_send_data, (void*) conn_ptr);
							}
						}
					}
				else
					{
					/* This is an AAL1 connection	*/
					/* Use the AAL1 parameters to	*/
					/* generate traffic				*/
					aal1_mode = ams_atm_aal1_proc_mode_determine (SDT_block_size, PFC_payload_size, FEC_enable);
					
					/* Compute the packet interarrival time	and the start time	*/
					aal1_gen_interval = ams_atm_aal1_cell_interarrival_time_determine (CBR_rate, SDT_block_size, 
														PFC_payload_size, aal1_mode, &aal1_start_time_offset, &aal1_cell_rate);
					
					aal1_pkt_size = ams_atm_aal1_pkt_size_determine (SDT_block_size, PFC_payload_size, aal1_mode);
					
					/* Schedule the first packet send time	*/
					op_intrpt_schedule_call (op_sim_time () + aal1_start_time_offset, AMSC_TGEN_DATA_GEN, 
						ams_traf_gen_aal1_data_gen, (void*) conn_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (Est_Con) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "Est_Con", "ams_traf_gen_v3 [Est_Con exit execs]")


			/** state (Est_Con) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "Est_Con", "wait", "tr_523", "ams_traf_gen_v3 [Est_Con -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Rel_Ind) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "Rel_Ind", state4_enter_exec, "ams_traf_gen_v3 [Rel_Ind enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [Rel_Ind enter execs]", state4_enter_exec)
				{
				/* This is a 'release indication' signal.					*/
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_str, "Connection terminated for call with call ref %d", conn_ptr->conn_reference);
					op_prg_odb_print_major (pid_string, "Received AAL RELEASE Indication signal.", 
								disp_str, OPC_NIL);
					}
				
				/* Cancel the 'call end' and 'generate data' events.		*/
				if(conn_ptr->aal_type != 1)
					{
					if (op_ev_valid (conn_ptr->next_pkt_handle) == OPC_TRUE)
						op_ev_cancel (conn_ptr->next_pkt_handle);
					
					if (op_ev_valid (conn_ptr->call_end_handle) == OPC_TRUE)
						op_ev_cancel (conn_ptr->call_end_handle);
					}
				else
					{
					if (op_ev_valid (conn_ptr->call_end_handle) == OPC_TRUE)
						op_ev_cancel (conn_ptr->call_end_handle);
					}
				
				/* Search the list of connections to check whether a connection		*/
				/* exists to the destination.										*/
				ams_traf_gen_connection_remove (conn_ptr->conn_reference);
				
				if (LTRACE_CALL_INFO_PRINT)
					{
					/* Print the call information	*/
					ams_traf_gen_call_info_print ();
					}
				
				if (conn_ptr->conn_type == AtmC_Conn_Type_SVC)
					{
					/* Schedule the next call	*/
					op_intrpt_schedule_call (op_sim_time () + 
												oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->call_intarrival_distptr), 
												conn_ptr->row_num, ams_traf_gen_call_start, (void*) OPC_NIL );
					}
				
				/* Free the session record										*/
				op_prg_mem_free (conn_ptr->traffic_gen_parms_ptr);
				op_prg_mem_free (conn_ptr);
				
				/* Free the connection handle                                   */
				ams_atm_conn_handle_destroy (incoming_conn_handle);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (Rel_Ind) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "Rel_Ind", "ams_traf_gen_v3 [Rel_Ind exit execs]")


			/** state (Rel_Ind) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "Rel_Ind", "wait", "tr_521", "ams_traf_gen_v3 [Rel_Ind -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Rel_Con) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "Rel_Con", state5_enter_exec, "ams_traf_gen_v3 [Rel_Con enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [Rel_Con enter execs]", state5_enter_exec)
				{
				/* This is a 'RELEASE Confirm' signal.			   			*/
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_str, "Connection terminated for call with call ref %d", conn_ptr->conn_reference);
				   	op_prg_odb_print_major (pid_string, "Received RELEASE Confirm signal.", 
								"Call complete.", disp_str, OPC_NIL);
					}
				
				/* Search the list of connections to check whether a connection		*/
				/* exists to the destination.										*/
				ams_traf_gen_connection_remove (conn_ptr->conn_reference);
				
				if (LTRACE_CALL_INFO_PRINT)
					{
					/* Print the call information	*/
					ams_traf_gen_call_info_print ();
					}
				
				if (conn_ptr->conn_type == AtmC_Conn_Type_SVC)
					{
					/* Schedule the next call	*/
					op_intrpt_schedule_call (op_sim_time () + 
											oms_dist_outcome (conn_ptr->traffic_gen_parms_ptr->call_intarrival_distptr), 
											conn_ptr->row_num, ams_traf_gen_call_start, (void*) OPC_NIL );
					}
				
				/* Free the session record	*/
				op_prg_mem_free (conn_ptr->traffic_gen_parms_ptr);
				op_prg_mem_free (conn_ptr);
				
				/* Free the connection handle 	*/
				ams_atm_conn_handle_destroy (incoming_conn_handle);
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (Rel_Con) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "Rel_Con", "ams_traf_gen_v3 [Rel_Con exit execs]")


			/** state (Rel_Con) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "Rel_Con", "wait", "tr_519", "ams_traf_gen_v3 [Rel_Con -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (schedule) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "schedule", state6_enter_exec, "ams_traf_gen_v3 [schedule enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [schedule enter execs]", state6_enter_exec)
				{
				/* Discover ATM	state information from process */
				/* registry as published by ATM Layer.		   */
				atm_state_ptr = ams_atm_state_info_get (my_id);
				
				/* Discover the list of SPVXs maintained by 	*/
				/* the call control module attached to this module */
				ams_traf_gen_spvx_conn_handle_list_get  ();
				
				/* Get a handle to the address table. It was published by ATM in 	*/
				/* the process registry and will be used to select ATM address		*/
				/* of destination nodes.											*/			
				ams_traf_gen_addr_table_handle_get ();
				
				/* For each row which is the number of concurrent sessions generate	*/
				/* a call interrupt to schedule a call.								*/
				for (count = 0; count < num_sources; count++)
					{
					traf_gen_child_id = op_topo_child (comp_id, OPC_OBJTYPE_GENERIC, count);
					op_ima_obj_attr_get (traf_gen_child_id, "Arrival Parameters", &arr_parm_id);
					
					arr_parm_child_id = op_topo_child (arr_parm_id, OPC_OBJTYPE_GENERIC, 0);
					op_ima_obj_attr_get (arr_parm_child_id, "Call Start Time", start_time_str);
					
					if (!strcmp (start_time_str, "End of Simulation"))
						{
						/* do not schedule any interrupts 	*/
						/* as the application is set to OFF */
						}
					else
						{
						start_time_handle = oms_dist_load_from_string (start_time_str);		
						start_time = oms_dist_outcome (start_time_handle);
					
						op_intrpt_schedule_call (op_sim_time () + start_time, count, 
												ams_traf_gen_call_start, (void*) OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (schedule) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "schedule", "ams_traf_gen_v3 [schedule exit execs]")


			/** state (schedule) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "schedule", "wait", "tr_540", "ams_traf_gen_v3 [schedule -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Rel_Req) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "Rel_Req", state7_enter_exec, "ams_traf_gen_v3 [Rel_Req enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_gen_v3 [Rel_Req enter execs]", state7_enter_exec)
				{
				/* Release Requests SIGNAL is generated by call control	*/
				/* to signal the deletion of a SPVX.					*/
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_str, "SPVX with call ref %d", conn_ptr->conn_reference);
				   	op_prg_odb_print_major (pid_string, "Received RELEASE Confirm signal.", 
											disp_str, OPC_NIL);
					}
				
				
				if (conn_ptr->conn_type == AtmC_Conn_Type_SPVC)
					{
					/* Cancel all future calls and packets to be sent via this  */
					/* SPVC. Start connection tear down procedure for this SPVC.*/		
					ams_traf_gen_call_end (conn_ptr, AMSC_PVC_TEARDOWN);
					}
				else
					{
					/* Cancel all future calls and packets to be sent via this  */
					/* SPVP. Start connection tear down procedure for this SPVP.*/		
					ams_traf_gen_call_end (conn_ptr, AMSC_SPVP_TEARDOWN);
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (Rel_Req) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "Rel_Req", "ams_traf_gen_v3 [Rel_Req exit execs]")


			/** state (Rel_Req) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "Rel_Req", "wait", "tr_551", "ams_traf_gen_v3 [Rel_Req -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_traf_gen_v3")
		}
	}




void
_op_ams_traf_gen_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_traf_gen_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print information. */
			ams_neighbor_data_print (nbr_data_ptr, ams_neighbor_desc_print_noop);
			}	
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_traf_gen_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_traf_gen_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_traf_gen_v3_svar function. */
#undef debug_mode
#undef avg_rate
#undef call_control_module_id
#undef pid_string
#undef to_call_control_stream_index
#undef my_id
#undef proc_record_list
#undef nbr_data_ptr
#undef delay_stat_data_ptr
#undef actual_load_bits_handle
#undef actual_load_pkts_handle
#undef actual_load_pps_handle
#undef actual_load_bps_handle
#undef global_actual_load_bits_handle
#undef global_actual_load_pkts_handle
#undef global_actual_load_pps_handle
#undef global_actual_load_bps_handle
#undef delay_handle
#undef delay_variance_handle
#undef num_sources
#undef conn_list
#undef proc_model_name
#undef own_process_record_handle
#undef my_node_id
#undef pvc_pvp_conn_list
#undef comp_id
#undef conn_ref
#undef node_name
#undef atm_state_ptr
#undef spvx_conn_handle_lptr
#undef CBR_rate
#undef SDT_block_size
#undef PFC_payload_size
#undef FEC_enable
#undef aal1_gen_interval
#undef aal1_pkt_size
#undef self_sink_check_done
#undef node_is_sink
#undef oms_aa_handle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_traf_gen_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_traf_gen_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_traf_gen_v3)",
		sizeof (ams_traf_gen_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_traf_gen_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_traf_gen_v3_state * ptr;
	FIN_MT (_op_ams_traf_gen_v3_alloc (obtype))

	ptr = (ams_traf_gen_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_traf_gen_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_traf_gen_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_traf_gen_v3_state		*prs_ptr;

	FIN_MT (_op_ams_traf_gen_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_traf_gen_v3_state *)gen_ptr;

	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("avg_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->avg_rate);
		FOUT
		}
	if (strcmp ("call_control_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_control_module_id);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("to_call_control_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_call_control_stream_index);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("proc_record_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->proc_record_list);
		FOUT
		}
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
		FOUT
		}
	if (strcmp ("delay_stat_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->delay_stat_data_ptr);
		FOUT
		}
	if (strcmp ("actual_load_bits_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_load_bits_handle);
		FOUT
		}
	if (strcmp ("actual_load_pkts_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_load_pkts_handle);
		FOUT
		}
	if (strcmp ("actual_load_pps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_load_pps_handle);
		FOUT
		}
	if (strcmp ("actual_load_bps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_load_bps_handle);
		FOUT
		}
	if (strcmp ("global_actual_load_bits_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_load_bits_handle);
		FOUT
		}
	if (strcmp ("global_actual_load_pkts_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_load_pkts_handle);
		FOUT
		}
	if (strcmp ("global_actual_load_pps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_load_pps_handle);
		FOUT
		}
	if (strcmp ("global_actual_load_bps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_load_bps_handle);
		FOUT
		}
	if (strcmp ("delay_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->delay_handle);
		FOUT
		}
	if (strcmp ("delay_variance_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->delay_variance_handle);
		FOUT
		}
	if (strcmp ("num_sources" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_sources);
		FOUT
		}
	if (strcmp ("conn_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->conn_list);
		FOUT
		}
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("pvc_pvp_conn_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvc_pvp_conn_list);
		FOUT
		}
	if (strcmp ("comp_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->comp_id);
		FOUT
		}
	if (strcmp ("conn_ref" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->conn_ref);
		FOUT
		}
	if (strcmp ("node_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->node_name);
		FOUT
		}
	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("spvx_conn_handle_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_conn_handle_lptr);
		FOUT
		}
	if (strcmp ("CBR_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->CBR_rate);
		FOUT
		}
	if (strcmp ("SDT_block_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->SDT_block_size);
		FOUT
		}
	if (strcmp ("PFC_payload_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->PFC_payload_size);
		FOUT
		}
	if (strcmp ("FEC_enable" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->FEC_enable);
		FOUT
		}
	if (strcmp ("aal1_gen_interval" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aal1_gen_interval);
		FOUT
		}
	if (strcmp ("aal1_pkt_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aal1_pkt_size);
		FOUT
		}
	if (strcmp ("self_sink_check_done" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->self_sink_check_done);
		FOUT
		}
	if (strcmp ("node_is_sink" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_is_sink);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

