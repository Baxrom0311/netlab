/* PROVENANCE: the reference's own process model ip/ip_traf_gen.pr.m, OPNET Modeler 14.5
 * standard model library, turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m ip_traf_gen -mod_dirs C:\Users\Docker\nlgen_pr
 * (20863 bytes, 636 lines as generated; sha256 835add4d53e415c491418f85232aa801c55d116d8efa7f1929f079a7665d1a8d).
 * The installation ships this model as a .pr.m only. Manifest row: model `ip_traf_gen` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: ip_traf_gen.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ip_traf_gen_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA39 6B2AFA39 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/** Include files.					**/
#include <ip_higher_layer_proto_reg_sup.h>
#include <ip_addr_v4.h>
#include <oms_dist_support.h>
#include <oms_pr.h>

/* Transition Macros				*/
#define		SELF_INTERRUPT (OPC_INTRPT_SELF == intrpt_type)
#define		STREAM_INTERRUPT (OPC_INTRPT_STRM == intrpt_type)

/** Constant definitions.			**/

/* Macro to check if trace is active	*/
#define		LTRACE_RPG_ACTIVE	(op_prg_odb_ltrace_active ("ip_traf_gen"))

#define		SEG_SIZE 			4800 /* 600 bytes */

/* Structure to hold information about a packet flow	*/
typedef struct IpT_Traf_Gen_Flow_Info
	{
	int					row_index;
	OmsT_Dist_Handle	packet_interarrival_time;
	OmsT_Dist_Handle	packet_size;
	IpT_Address			dest_address;
	int					tos;
	} IpT_Traf_Gen_Flow_Info;

/** Function prototypes.			**/
static void		ip_traf_gen_dispatcher_register_self (void);
static void		ip_traf_gen_dispatcher_sv_init (void);
static void		ip_traf_gen_generate_packet (void);
static void		ip_traf_gen_packet_destroy (void);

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
	IpT_Traf_Gen_Flow_Info*			ip_traf_gen_flow_info_array                     ;	/* Array for storing the flow information configured.  */
	int	                    		higher_layer_proto_id                           ;	/* Protocol ID assigned by IP  */
	Ici*	                   		ip_encap_req_ici_ptr                            ;	/* ici to be associated with packets being sent to ip_encap  */
	Stathandle	             		traf_delay                                      ;
	Stathandle	             		traf_sent_bps                                   ;
	Stathandle	             		traf_rcvd_bps                                   ;
	Stathandle	             		traf_sent_pps                                   ;
	Stathandle	             		traf_rcvd_pps                                   ;
	} ip_traf_gen_state;

#define my_objid                		op_sv_ptr->my_objid
#define my_node_objid           		op_sv_ptr->my_node_objid
#define my_subnet_objid         		op_sv_ptr->my_subnet_objid
#define ip_traf_gen_flow_info_array		op_sv_ptr->ip_traf_gen_flow_info_array
#define higher_layer_proto_id   		op_sv_ptr->higher_layer_proto_id
#define ip_encap_req_ici_ptr    		op_sv_ptr->ip_encap_req_ici_ptr
#define traf_delay              		op_sv_ptr->traf_delay
#define traf_sent_bps           		op_sv_ptr->traf_sent_bps
#define traf_rcvd_bps           		op_sv_ptr->traf_rcvd_bps
#define traf_sent_pps           		op_sv_ptr->traf_sent_pps
#define traf_rcvd_pps           		op_sv_ptr->traf_rcvd_pps

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ip_traf_gen_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ip_traf_gen_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ip_traf_gen_dispatcher_sv_init (void)
	{

	/** Initializes all state variables used in this process model.	**/
	FIN (ip_traf_gen_dispatcher_sv_init ());

	/* Obtain the object identifiers for the surrounding module,	*/
	/* node and subnet.												*/
	my_objid         = op_id_self ();
	my_node_objid    = op_topo_parent (my_objid);
	my_subnet_objid  = op_topo_parent (my_node_objid);

	/* Create the ici that will be associated with packets being 	*/
	/* sent to IP.													*/
	ip_encap_req_ici_ptr = op_ici_create ("ip_encap_req_v4");
	
	traf_delay = op_stat_reg ("IP Traffic Generator.Delay (secs)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	traf_sent_bps = op_stat_reg ("IP Traffic Generator.Traffic Sent (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	traf_sent_pps = op_stat_reg ("IP Traffic Generator.Traffic Sent (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	traf_rcvd_bps = op_stat_reg ("IP Traffic Generator.Traffic Received (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	traf_rcvd_pps = op_stat_reg ("IP Traffic Generator.Traffic Received (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	
	FOUT;
	}

static void
ip_traf_gen_dispatcher_register_self (void)
	{
	char				proc_model_name [128];
	OmsT_Pr_Handle		own_process_record_handle;
	Prohandle			own_prohandle;

	/** Get a higher layer protocol ID from IP and register this 	**/
	/** process in the model-wide process registry to be discovered **/
	/** by the lower layer.											**/
	FIN (ip_traf_gen_dispatcher_register_self ());

	/* Register RPG as a higher layer protocol over IP layer 		*/
	/* and retrieve an auto-assigned protocol id.					*/
   	higher_layer_proto_id = IpC_Protocol_Unspec;
	Ip_Higher_Layer_Protocol_Register ("ip_traf_gen", &higher_layer_proto_id);
	
	/* Obtain the process model name and process handle.			*/
	op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
	own_prohandle = op_pro_self ();

	/* Register this process in the model-wide process registry		*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register 
		(my_node_objid, my_objid, own_prohandle, proc_model_name);

	/* Set the protocol attribute to the same string we used in	*/
	/* Ip_Higher_Layer_Protocol_Register. Necessary for ip_encap*/
	/* to discover this process. Set the module object id also.	*/
	oms_pr_attr_set (own_process_record_handle,
					 "protocol", 		OMSC_PR_STRING, "ip_traf_gen",
					 "module objid",	OMSC_PR_OBJID,	my_objid,
			 		 OPC_NIL);
	FOUT;
	}

static void
ip_traf_gen_packet_flow_info_read (void)
	{
	int				i, row_count;
	char			temp_str[256];
	Objid			trafgen_params_comp_objid;
	Objid			ith_flow_attr_objid;
	double			start_time;
	char			dist_name [512];
	/** Read in the RPG Start Time simulation attribute and the packet flow	**/
	/** configuration attributes.											**/

	FIN (ip_traf_gen_packet_flow_info_read (void));

	/* Get a handle to the Traffic Generation Parameters compound attribute.*/
	op_ima_obj_attr_get (my_objid, "Traffic Generation Parameters", &trafgen_params_comp_objid);

	/* Obtain the row count 												*/
	row_count = op_topo_child_count (trafgen_params_comp_objid, OPC_OBJTYPE_GENERIC);

	/* If there are no flows specified, exit from the function				*/
	if (row_count == 0)
		{
		ip_traf_gen_flow_info_array = OPC_NIL;

		FOUT;
		}

	/* Allocate enough memory to hold all the information.					*/
	ip_traf_gen_flow_info_array = (IpT_Traf_Gen_Flow_Info*) op_prg_mem_alloc (sizeof (IpT_Traf_Gen_Flow_Info) * row_count);

	/* Loop through each row and read in the information specified.			*/
	for (i = 0; i < row_count; i++)
		{
		/* Get the object ID of the associated row for the ith child.		*/
		ith_flow_attr_objid = op_topo_child (trafgen_params_comp_objid, OPC_OBJTYPE_GENERIC, i);

		/* Read in the start time.											*/
		op_ima_obj_attr_get (ith_flow_attr_objid, "Start Time", &start_time);

		/* Schedule an interrupt for the start time of this flow.			*/
		/* Use the row index as the interrupt code, so that we can handle	*/
		/* the interrupt correctly.											*/
		op_intrpt_schedule_self (start_time, i);
		
		/* Read in the packet inter-arrival time and packet size 			*/
		op_ima_obj_attr_get (ith_flow_attr_objid, "Packet Inter-Arrival Time", dist_name);		
		ip_traf_gen_flow_info_array[i].packet_interarrival_time = oms_dist_load_from_string (dist_name);
		
		op_ima_obj_attr_get (ith_flow_attr_objid, "Packet Size", dist_name);
		
		ip_traf_gen_flow_info_array[i].packet_size = oms_dist_load_from_string (dist_name);

		/* Read in the destination IP address.								*/
		op_ima_obj_attr_get (ith_flow_attr_objid, "Destination IP Address", 
			temp_str);
		ip_traf_gen_flow_info_array[i].dest_address = ip_address_create (temp_str);
		
		/* Read the type-of-service */
		op_ima_obj_attr_get (ith_flow_attr_objid, "Type of Service",
			&ip_traf_gen_flow_info_array[i].tos);
		}

	FOUT;
	}

static void
ip_traf_gen_generate_packet (void)
	{
	int			row_num;
	Packet		*pkt_ptr;
	char		dest_address_str [IPC_ADDR_STR_LEN];
	double		pk_size;
	
	/** A packet needs to be generated for a particular flow	**/
	/** Generate the packet of an appropriate size and send it	**/
	/** to IP. Also schedule an event for the next packet		**/
	/** generation time for this flow.							**/
	
	FIN (ip_traf_gen_generate_packet ());
	
	/* Identify the right packet flow using the interrupt code	*/
	row_num = op_intrpt_code ();
	
	/* Schedule a self interrupt for the next packet generation	*/
	/* time. The netx packet generation time will be the current*/
	/* time + the packet inter-arrival time. The interrupt code	*/
	/* will be the row number.									*/
	op_intrpt_schedule_self 
		(op_sim_time () + 
			oms_dist_outcome (ip_traf_gen_flow_info_array[row_num].packet_interarrival_time), row_num);

	/* Create an unformatted packet. The packet size should be	*/
	/* the specified packet size. Multiply the value by 8 to	*/
	/* convert it into bits.									*/
	pk_size = 8 * (int) oms_dist_outcome (ip_traf_gen_flow_info_array[row_num].packet_size);
	pkt_ptr = op_pk_create (pk_size);
	
	op_stat_write (traf_sent_bps, pk_size);
	op_stat_write (traf_sent_bps, 0.0);
	op_stat_write (traf_sent_pps, 1.0);
	op_stat_write (traf_sent_pps, 0.0);
	
	/* Print out a trace message.								*/
	if (LTRACE_RPG_ACTIVE)
		{
		ip_address_print (dest_address_str, ip_traf_gen_flow_info_array[row_num].dest_address);
		op_prg_odb_print_major ("Sending a packet to the address",
								dest_address_str, OPC_NIL);
		}

	/* Set the destination address in the ici.					*/
	op_ici_attr_set (ip_encap_req_ici_ptr, "dest_addr", 
		ip_traf_gen_flow_info_array[row_num].dest_address);

	op_ici_attr_set (ip_encap_req_ici_ptr, "Type of Service", 
		ip_traf_gen_flow_info_array[row_num].tos);
	
	/* Install the ici 											*/
	op_ici_install (ip_encap_req_ici_ptr);
	
	/* Send the packet											*/
	/* Since we are reusing the ici we should use				*/
	/* op_pk_send_forced. Otherwise if two flows generate a 	*/
	/* packet at the same time, the second packet genration will*/
	/* overwrite the ici before the first packet is processed by*/
	/* ip_encap.												*/
	op_pk_send_forced (pkt_ptr, 0);
	
	/* Uninstall the ici.										*/
	op_ici_install (OPC_NIL);
	
	FOUT;
	}

static void
ip_traf_gen_packet_destroy (void)
	{
	Packet*			packet_ptr;
	Ici*			ip_encap_ind_ici_ptr;
	char			src_address_str [IPC_ADDR_STR_LEN];
	IpT_Address		src_address;
	double			pk_size;
	
	/** Get a packet from IP and destroy it. Destroy	**/
	/** the accompanying ici also.						**/

	FIN (ip_traf_gen_packet_destroy (void));
	
	/* Get the ip_encap_ind_v4 accompanying the packet	*/
	ip_encap_ind_ici_ptr = op_intrpt_ici ();

	/* Print a trace message							*/
	if (LTRACE_RPG_ACTIVE)
		{
		/* Get the source address from the ici.			*/
		op_ici_attr_get (ip_encap_ind_ici_ptr, "src_addr", &src_address);
		ip_address_print (src_address_str, src_address);
		op_prg_odb_print_major ("Received a packet from",
								src_address_str, OPC_NIL);
		}

	/* Destroy the ici.									*/
	op_ici_destroy (ip_encap_ind_ici_ptr);

	/* Get the packet and destroy it					*/
	packet_ptr = op_pk_get (0);
	pk_size = (double) op_pk_total_size_get (packet_ptr);

	op_stat_write (traf_rcvd_bps, pk_size);
	op_stat_write (traf_rcvd_bps, 0.0);
	op_stat_write (traf_rcvd_pps, 1.0);
	op_stat_write (traf_rcvd_pps, 0.0);
	op_stat_write (traf_delay, op_sim_time () - op_pk_creation_time_get (packet_ptr));
	
	op_pk_destroy (packet_ptr);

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
	void ip_traf_gen (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ip_traf_gen_init (int * init_block_ptr);
	void _op_ip_traf_gen_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ip_traf_gen_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ip_traf_gen_alloc (VosT_Obtype, int);
	void _op_ip_traf_gen_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ip_traf_gen (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ip_traf_gen ());

		{
		/* Temporary Variables */
		/* Variable to hold the interrup type.		*/
		int						intrpt_type;
		/* End of Temporary Variables */


		FSM_ENTER ("ip_traf_gen")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "ip_traf_gen [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ip_traf_gen [init enter execs]", state0_enter_exec)
				{
				/* Initialize the state variables used by this model.					*/
				ip_traf_gen_dispatcher_sv_init ();
				
				/* Obtain a higher layer protocol ID from IP and register this process	*/
				/* in the global registry.												*/
				ip_traf_gen_dispatcher_register_self ();
				
				/* Read in the traffic flow information.								*/
				ip_traf_gen_packet_flow_info_read ();
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "ip_traf_gen [init exit execs]")
				FSM_PROFILE_SECTION_IN ("ip_traf_gen [init exit execs]", state0_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "wait", "tr_31", "ip_traf_gen [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "ip_traf_gen [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ip_traf_gen")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "ip_traf_gen [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("ip_traf_gen [wait exit execs]", state1_exit_exec)
				{
				/* Get the interrupt type. This will be used to determine	*/
				/* whether this is a self interrupt to generate a packet or	*/
				/* a stream interrupt from ip_encap.						*/	
				intrpt_type = op_intrpt_type ();
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("ip_traf_gen [wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (STREAM_INTERRUPT)
			FSM_TEST_COND (SELF_INTERRUPT)
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ip_traf_gen_packet_destroy ();, "STREAM_INTERRUPT", "ip_traf_gen_packet_destroy ()", "wait", "wait", "tr_37", "ip_traf_gen [wait -> wait : STREAM_INTERRUPT / ip_traf_gen_packet_destroy ()]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ip_traf_gen_generate_packet ();, "SELF_INTERRUPT", "ip_traf_gen_generate_packet ()", "wait", "wait", "tr_35", "ip_traf_gen [wait -> wait : SELF_INTERRUPT / ip_traf_gen_generate_packet ()]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ip_traf_gen")
		}
	}




void
_op_ip_traf_gen_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ip_traf_gen_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ip_traf_gen_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ip_traf_gen_svar function. */
#undef my_objid
#undef my_node_objid
#undef my_subnet_objid
#undef ip_traf_gen_flow_info_array
#undef higher_layer_proto_id
#undef ip_encap_req_ici_ptr
#undef traf_delay
#undef traf_sent_bps
#undef traf_rcvd_bps
#undef traf_sent_pps
#undef traf_rcvd_pps

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ip_traf_gen_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ip_traf_gen_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ip_traf_gen)",
		sizeof (ip_traf_gen_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ip_traf_gen_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ip_traf_gen_state * ptr;
	FIN_MT (_op_ip_traf_gen_alloc (obtype))

	ptr = (ip_traf_gen_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ip_traf_gen [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ip_traf_gen_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ip_traf_gen_state		*prs_ptr;

	FIN_MT (_op_ip_traf_gen_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ip_traf_gen_state *)gen_ptr;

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
	if (strcmp ("ip_traf_gen_flow_info_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_traf_gen_flow_info_array);
		FOUT
		}
	if (strcmp ("higher_layer_proto_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->higher_layer_proto_id);
		FOUT
		}
	if (strcmp ("ip_encap_req_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_encap_req_ici_ptr);
		FOUT
		}
	if (strcmp ("traf_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->traf_delay);
		FOUT
		}
	if (strcmp ("traf_sent_bps" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->traf_sent_bps);
		FOUT
		}
	if (strcmp ("traf_rcvd_bps" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->traf_rcvd_bps);
		FOUT
		}
	if (strcmp ("traf_sent_pps" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->traf_sent_pps);
		FOUT
		}
	if (strcmp ("traf_rcvd_pps" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->traf_rcvd_pps);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

