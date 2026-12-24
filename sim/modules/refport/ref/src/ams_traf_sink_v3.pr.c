/* PROVENANCE: the reference's own process model atm/ams_traf_sink_v3.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m ams_traf_sink_v3 -mod_dirs C:\Users\Docker\nlgen_pr
 * (20458 bytes, 620 lines as generated; sha256 d4a4a3dad965eddd27f5ae507cdcbd7f69772f9740300fe2fffd22d9d26e1d6b).
 * The installation ships this model as a .pr.m only. Manifest row: model `ams_traf_sink_v3` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: ams_traf_sink_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_traf_sink_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A54 6B2B1A54 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <oms_stat_support.h>
#include <oms_pr.h>

/* Defines for expected interrupt types. */
#define AAL_SIGNAL	 	((op_intrpt_type () == OPC_INTRPT_REMOTE) && 	\
						 (op_intrpt_code () == AMSC_INTERFACE_SIGNAL))

#define CONN_DATA 		((op_intrpt_type () == OPC_INTRPT_STRM))

#define NEIGHBOR_NOTIFY	((op_intrpt_type () == OPC_INTRPT_REMOTE) && 	\
						 (op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))


/* Defines for trace statements. */
#define LTRACE_ACTIVE	(debug_mode && 									\
							(op_prg_odb_ltrace_active ("ams") || 		\
							 op_prg_odb_ltrace_active ("ams_traf") ||	\
							 op_prg_odb_ltrace_active ("ams_traf_sink")))

#define LTRACE_CONNECT_ACTIVE 	(debug_mode &&							\
							op_prg_odb_ltrace_active ("connect"))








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
	char	                   		pid_string [128]                                ;
	int	                    		accept_flag                                     ;
	AmsT_Neighbor_Data*	    		neighbor_data_ptr                               ;
	Stathandle	             		actual_thruput_bits_handle                      ;
	Stathandle	             		actual_thruput_pkts_handle                      ;
	Stathandle	             		actual_thruput_bps_handle                       ;
	Stathandle	             		actual_thruput_pps_handle                       ;
	Stathandle	             		global_actual_thruput_bits_handle               ;
	Stathandle	             		global_actual_thruput_pkts_handle               ;
	Stathandle	             		global_actual_thruput_bps_handle                ;
	Stathandle	             		global_actual_thruput_pps_handle                ;
	} ams_traf_sink_v3_state;

#define debug_mode              		op_sv_ptr->debug_mode
#define pid_string              		op_sv_ptr->pid_string
#define accept_flag             		op_sv_ptr->accept_flag
#define neighbor_data_ptr       		op_sv_ptr->neighbor_data_ptr
#define actual_thruput_bits_handle		op_sv_ptr->actual_thruput_bits_handle
#define actual_thruput_pkts_handle		op_sv_ptr->actual_thruput_pkts_handle
#define actual_thruput_bps_handle		op_sv_ptr->actual_thruput_bps_handle
#define actual_thruput_pps_handle		op_sv_ptr->actual_thruput_pps_handle
#define global_actual_thruput_bits_handle		op_sv_ptr->global_actual_thruput_bits_handle
#define global_actual_thruput_pkts_handle		op_sv_ptr->global_actual_thruput_pkts_handle
#define global_actual_thruput_bps_handle		op_sv_ptr->global_actual_thruput_bps_handle
#define global_actual_thruput_pps_handle		op_sv_ptr->global_actual_thruput_pps_handle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_traf_sink_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_traf_sink_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif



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
	void ams_traf_sink_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_traf_sink_v3_init (int * init_block_ptr);
	void _op_ams_traf_sink_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_traf_sink_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_traf_sink_v3_alloc (VosT_Obtype, int);
	void _op_ams_traf_sink_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_traf_sink_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_traf_sink_v3 ());

		{
		/* Temporary Variables */
		Ici*		if_iciptr;
		int			primitive;
		double		delay;
		double		delay_variance;
		Packet*		pkptr;
		AtmT_Connection_Handle  atm_connection_handle = AMSC_CONN_HANDLE_NIL;
		AmsT_Traf_Contract*		tmp_traf_con_ptr = OPC_NIL;
		
		/* Statistics for Delay and Delay variation */
		Stathandle*  delay_handle_ptr;
		Stathandle*  delay_variance_handle_ptr;
		OmsT_Stat_Data*	delay_stat_data_ptr;
		
		/* Registry variables. */
		Objid				my_id;
		Objid				own_node_objid;
		Prohandle			own_prohandle;
		char				proc_model_name [128];
		OmsT_Pr_Handle		own_process_record_handle;
		
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("ams_traf_sink_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (sink) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "sink", state0_enter_exec, "ams_traf_sink_v3 [sink enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_sink_v3 [sink enter execs]", state0_enter_exec)
				{
				/* Five interrupt types are expected:						*/
				/* 1. Neighbor notification.								*/
				/* 2. SETUP Indication										*/
				/* 3. data arrival 											*/
				/* 4. RELEASE Indication									*/
				/* 5. RELEASE Confirm										*/
				
				
				/* Determine which occured and take appropriate				*/
				/* the action.												*/
				if (NEIGHBOR_NOTIFY)
					{
					/* This is a neighbor notification.						*/
					if (LTRACE_ACTIVE)
						op_prg_odb_print_major (pid_string, "Received neighbor notification.", 
									OPC_NIL);
				
					/* Handle the neighbor notification.					*/
					ams_neighbor_interrupt_handle (neighbor_data_ptr, 
								ams_neighbor_interrupt_noop, OPC_NIL);
					}
				
				else if (CONN_DATA)
					{
					/* This is an interrupt caused by an incoming packet.	*/
					/* We must sink the packet.								*/
					if (LTRACE_ACTIVE)
						op_prg_odb_print_major (pid_string, "Received DATA from AAL.", 
									"Sinking DATA packet.", OPC_NIL);
				
					/* Get the packet from the stream						*/
					pkptr = op_pk_get (op_intrpt_strm ());
				
					/* The delay can be computed only at the sink. So send the      */
				    /* stat handle for the delay and delay variation and the        */
				    /* stat data ptr (oms_stat_data) to the other side in the pkt   */
					/* Get the stat handles and the stat info from the pkt	*/
				    op_pk_fd_get (pkptr, 0,  &delay_handle_ptr);
				    op_pk_fd_get (pkptr, 1,  &delay_variance_handle_ptr);
				    op_pk_fd_get (pkptr, 2,  &delay_stat_data_ptr);
				 
				
					/* Compute the end to end delay							*/
					delay = op_sim_time () - op_pk_creation_time_get (pkptr);
				
					/* Add the sample to the stat data maintained externally */
					oms_stat_sample_add (delay_stat_data_ptr, delay);
					delay_variance = oms_stat_variance_obtain (delay_stat_data_ptr); 
				
					/* Update throughput statistics							*/
					op_stat_write (actual_thruput_bits_handle, (double) op_pk_total_size_get (pkptr));
					op_stat_write (actual_thruput_pkts_handle, 1);
					op_stat_write (actual_thruput_bps_handle, (double) op_pk_total_size_get (pkptr));
					op_stat_write (actual_thruput_bps_handle, 0.0);
					op_stat_write (actual_thruput_pps_handle, 1);
					op_stat_write (actual_thruput_pps_handle, 0.0);
					op_stat_write (*delay_handle_ptr, delay);
					op_stat_write (*delay_variance_handle_ptr, delay_variance);
					op_stat_write (global_actual_thruput_bits_handle, (double) op_pk_total_size_get (pkptr));
					op_stat_write (global_actual_thruput_pkts_handle, 1);
					op_stat_write (global_actual_thruput_bps_handle, (double) op_pk_total_size_get (pkptr));
					op_stat_write (global_actual_thruput_bps_handle, 0.0);
					op_stat_write (global_actual_thruput_pps_handle, 1);
					op_stat_write (global_actual_thruput_pps_handle, 0.0);
				
					/* Obtain packet and destroy it.						*/
				    op_pk_destroy (pkptr);
					}
				
				else if (AAL_SIGNAL)
					{
					/* This is a signal from the AAL.						*/
					/* Determine which signal.								*/
					if_iciptr = op_intrpt_ici ();
					op_ici_attr_get (if_iciptr, "primitive", &primitive);
					op_ici_attr_get (if_iciptr, "atm conn handle", &atm_connection_handle);
				
					/* Switch on the primitive.								*/
					switch (primitive)
						{
						case AMSC_SETUP_Ind:
							{
							/* This is an AAL ESTABLISH Indication signal.	*/
							if (LTRACE_ACTIVE)
								op_prg_odb_print_major (pid_string, "Received SETUP Indication signal.", OPC_NIL);
				
							/* The accept flag is true.                 */
				            if (LTRACE_ACTIVE)
				                op_prg_odb_print_minor ("Connection accepted.", OPC_NIL);
				
							/* Obtain the pointer to traffic contract data structure from the connection handle */
							ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_TRAF_CONTRACT_PTR, &tmp_traf_con_ptr);
				
							/* Set the connection type in the connection handle */
							if (tmp_traf_con_ptr->pvc_connection == AmsC_Conn_PVC_True)
								ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SPVC);
							else
								ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SVC);
				 
				            /* Register this node as the application for */
				            /* this connection                           */
				            ams_atm_conn_client_register (atm_connection_handle, neighbor_data_ptr);
				 
							break;
							}
				
						case AMSC_RELEASE_Ind:
							{
							if (LTRACE_ACTIVE)
								op_prg_odb_print_major (pid_string, "Received AAL RELEASE Indication signal.", 
											"Connection terminated.", OPC_NIL);
				
							break;
							}
				
						case AMSC_RELEASE_Con:
							{
							if (LTRACE_ACTIVE)
								op_prg_odb_print_major (pid_string, "Received AAL RELEASE Confirm signal.", 
											"Connection terminated.", OPC_NIL);
				
							break;
							}
				
						default:
							{
							op_sim_end (pid_string, "Received unexpected signal.", OPC_NIL, OPC_NIL);
							}
						}
					}
				else
					{
					op_sim_end (pid_string, "Received unexpected interrupt.", OPC_NIL, OPC_NIL);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ams_traf_sink_v3")


			/** state (sink) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "sink", "ams_traf_sink_v3 [sink exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_sink_v3 [sink exit execs]", state0_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (sink) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "sink", "sink", "tr_0", "ams_traf_sink_v3 [sink -> sink : default / ]")
				/*---------------------------------------------------------*/



			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (1, "INIT", "ams_traf_sink_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_sink_v3 [INIT enter execs]", state1_enter_exec)
				{
				/* Determine whether or not the simulation is in debug	*/
				/* mode.  Traces will only be enabled if 'debug_mode'	*/
				/* is true.												*/
				debug_mode = op_sim_debug ();
				sprintf (pid_string, "ams_traf_sink PID (%d)", op_pro_id (op_pro_self ()));
				
				/* Accept all incoming connections                      */
				accept_flag = OPC_TRUE;
				
				/* Obtain and send out neighbor information. 			*/
				neighbor_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (neighbor_data_ptr, AMSC_MTYPE_ATM_CLIENT);
				
				/* Register statistic handles							*/
				actual_thruput_bits_handle = op_stat_reg ("ATM.Throughput (bits)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				actual_thruput_pkts_handle = op_stat_reg ("ATM.Throughput (pkts)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				actual_thruput_bps_handle = op_stat_reg ("ATM.Throughput (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				actual_thruput_pps_handle = op_stat_reg ("ATM.Throughput (pkts/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				global_actual_thruput_bits_handle = op_stat_reg ("ATM.Global Throughput (bits)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				global_actual_thruput_pkts_handle = op_stat_reg ("ATM.Global Throughput (pkts)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				global_actual_thruput_bps_handle = op_stat_reg ("ATM.Global Throughput (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				global_actual_thruput_pps_handle = op_stat_reg ("ATM.Global Throughput (pkts/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				
				/* Prepare variables required for process registration */
				
				/* Obtain the object ID of surrounding module */
				my_id = op_id_self ();
				
				/* Obtain the node's objid. */
				own_node_objid = op_topo_parent (my_id);
				
				/* Obtain the process's prohandle. 	*/
				own_prohandle = op_pro_self ();
				 
				/* Obtain the name of the process.  It is the "process model" attribute of the module. */
				op_ima_obj_attr_get (my_id, "process model", proc_model_name);
				
				/* Register the process in the model-wide registry. */
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid,
					my_id, own_prohandle, proc_model_name);
				
				/* Register the protocol attribute in the process registry	*/
				oms_pr_attr_set (own_process_record_handle, 
					"protocol",  OMSC_PR_STRING, "atm_traf_sink",
					OPC_NIL);
				
					
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_traf_sink_v3")


			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "INIT", "ams_traf_sink_v3 [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_traf_sink_v3 [INIT exit execs]", state1_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "INIT", "sink", "tr_1", "ams_traf_sink_v3 [INIT -> sink : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (1,"ams_traf_sink_v3")
		}
	}




void
_op_ams_traf_sink_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_traf_sink_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print information. */
			ams_neighbor_data_print (neighbor_data_ptr, ams_neighbor_desc_print_noop);
			}	
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_traf_sink_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_traf_sink_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_traf_sink_v3_svar function. */
#undef debug_mode
#undef pid_string
#undef accept_flag
#undef neighbor_data_ptr
#undef actual_thruput_bits_handle
#undef actual_thruput_pkts_handle
#undef actual_thruput_bps_handle
#undef actual_thruput_pps_handle
#undef global_actual_thruput_bits_handle
#undef global_actual_thruput_pkts_handle
#undef global_actual_thruput_bps_handle
#undef global_actual_thruput_pps_handle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_traf_sink_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_traf_sink_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_traf_sink_v3)",
		sizeof (ams_traf_sink_v3_state));
	*init_block_ptr = 2;

	FRET (obtype)
	}

VosT_Address
_op_ams_traf_sink_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_traf_sink_v3_state * ptr;
	FIN_MT (_op_ams_traf_sink_v3_alloc (obtype))

	ptr = (ams_traf_sink_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_traf_sink_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_traf_sink_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_traf_sink_v3_state		*prs_ptr;

	FIN_MT (_op_ams_traf_sink_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_traf_sink_v3_state *)gen_ptr;

	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("accept_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->accept_flag);
		FOUT
		}
	if (strcmp ("neighbor_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->neighbor_data_ptr);
		FOUT
		}
	if (strcmp ("actual_thruput_bits_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_thruput_bits_handle);
		FOUT
		}
	if (strcmp ("actual_thruput_pkts_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_thruput_pkts_handle);
		FOUT
		}
	if (strcmp ("actual_thruput_bps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_thruput_bps_handle);
		FOUT
		}
	if (strcmp ("actual_thruput_pps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->actual_thruput_pps_handle);
		FOUT
		}
	if (strcmp ("global_actual_thruput_bits_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_thruput_bits_handle);
		FOUT
		}
	if (strcmp ("global_actual_thruput_pkts_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_thruput_pkts_handle);
		FOUT
		}
	if (strcmp ("global_actual_thruput_bps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_thruput_bps_handle);
		FOUT
		}
	if (strcmp ("global_actual_thruput_pps_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_actual_thruput_pps_handle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

