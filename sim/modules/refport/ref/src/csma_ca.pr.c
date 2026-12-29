/* PROVENANCE: the reference's own process model base/csma_ca.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m csma_ca -mod_dirs C:\Users\Docker\nlgen_pr
 * (22774 bytes, 713 lines as generated; sha256 92636e24ab428f1ab8481105d102ef58f8eabdd63c023f9f256a39009988ca07).
 * The installation ships this model as a .pr.m only. Manifest row: model `csma_ca` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: csma_ca.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char csma_ca_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A6A 6B2B1A6A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/****************************************/
/* Copyright (c) 1987-2007 */
/* by OPNET Technologies, Inc. */
/* (A Delaware Corporation) */
/* 7255 Woodmont Av., Suite 250  */
/*     Bethesda, MD 20814, U.S.A.       */
/* All Rights Reserved. */
/****************************************/

#include <csma_ca.h>
#include <math.h>

#include <jammers.h>

#define WPANC_CSMA_TIMER_EXPIRED -1

#define NWK_STRM					0
#define WIRELESS_STRM				1

#define CH_FREE 				(wpan_csma_is_channel_free () == OPC_TRUE)
#define BACKOFF_TIMER_EXPIRED 	(op_intrpt_type () == OPC_INTRPT_SELF && op_intrpt_code () == WPANC_CSMA_TIMER_EXPIRED)
#define BACKOFF_LIMIT_REACHED 	(num_backoffs == max_backoffs)
#define INVOKED 				(op_intrpt_type () == OPC_INTRPT_PROCESS || op_intrpt_type () == OPC_INTRPT_STRM || op_intrpt_type () == OPC_INTRPT_SELF)
#define PAN_LOST		 		(op_intrpt_type() == OPC_INTRPT_REMOTE && op_intrpt_code() == WPANC_PARENT_LOST)
#define NODE_FAILURE	 		(op_intrpt_type() == OPC_INTRPT_FAIL)
#define NODE_RECOVERY	 		(op_intrpt_type() == OPC_INTRPT_RECOVER)

void wpan_csma_schedule_backoff ();
void wpan_csma_init ();
void wpan_csma_notify_parent (int status);
void wpan_csma_send_packet ();
void wpan_csma_pkt_drop ();
void wpan_csma_stats_update ();
void wpan_csma_local_mac_delay_stats_update ();
void wpan_csma_stat_register ();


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
	int	                    		num_backoffs                                    ;
	WPAN_Modmem_Info*	      		modmem_ptr                                      ;
	double	                 		unit_backoff_period                             ;
	int	                    		backoff_exponent                                ;
	Prohandle	              		parent_prohandle                                ;
	Packet *	               		pkptr                                           ;
	Evhandle	               		backoff_evhandle                                ;
	Stathandle	             		gbl_sent_stathandle                             ;
	Stathandle	             		gbl_mac_delay_stathandle                        ;
	Stathandle	             		sent_stathandle                                 ;
	Stathandle	             		mac_delay_stathandle                            ;
	int	                    		max_backoffs                                    ;
	int	                    		csma_init_performed                             ;
	} csma_ca_state;

#define num_backoffs            		op_sv_ptr->num_backoffs
#define modmem_ptr              		op_sv_ptr->modmem_ptr
#define unit_backoff_period     		op_sv_ptr->unit_backoff_period
#define backoff_exponent        		op_sv_ptr->backoff_exponent
#define parent_prohandle        		op_sv_ptr->parent_prohandle
#define pkptr                   		op_sv_ptr->pkptr
#define backoff_evhandle        		op_sv_ptr->backoff_evhandle
#define gbl_sent_stathandle     		op_sv_ptr->gbl_sent_stathandle
#define gbl_mac_delay_stathandle		op_sv_ptr->gbl_mac_delay_stathandle
#define sent_stathandle         		op_sv_ptr->sent_stathandle
#define mac_delay_stathandle    		op_sv_ptr->mac_delay_stathandle
#define max_backoffs            		op_sv_ptr->max_backoffs
#define csma_init_performed     		op_sv_ptr->csma_init_performed

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	csma_ca_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((csma_ca_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

void
wpan_csma_init ()
	{
	int 	inv_mode;
	Objid	self_id;
	Objid 	csma_objid;
	Objid 	csma_info_objid;

	
	FIN (wpan_csma_init ());
	
	/* get the packet that needs to be transmitted */
	pkptr = op_pro_argmem_access ();
	
	/* initialize the state variable */
	num_backoffs = 0;
	
	/* Perform initialization that needs to be performed once during a simulation */
	if (csma_init_performed != 1)
		{
		parent_prohandle = op_pro_invoker (op_pro_self (), &inv_mode);
		
		/* Read in the module wide memory */
		modmem_ptr = op_pro_modmem_access ();
	
		/* Read in CSMA CA parameters */
		self_id = op_id_self ();
		op_ima_obj_attr_get (self_id, "CSMA-CA Parameters", &csma_objid);
		csma_info_objid = op_topo_child (csma_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (csma_info_objid, "Maximum Number of Backoffs", &max_backoffs);
		op_ima_obj_attr_get (csma_info_objid, "Minimum Backoff Exponent", &backoff_exponent);
		wpan_csma_stat_register ();
		csma_init_performed = 1;
		}
	
	/* Using the current symbol rate calculate the unit backoff period */
	unit_backoff_period = 20.0 * (1.0/modmem_ptr->symbol_rate);	
	
	wpan_csma_schedule_backoff ();
		
	FOUT;
	
	}

void
wpan_csma_stat_register ()
	{
	
	FIN (wpan_csma_stat_register ());
	
	gbl_sent_stathandle = op_stat_reg ("ZigBee 802_15_4 MAC.Data Traffic Sent (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	gbl_mac_delay_stathandle = op_stat_reg ("ZigBee 802_15_4 MAC.Media Access Delay (sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);		
	sent_stathandle = op_stat_reg ("ZigBee 802_15_4 MAC.Data Traffic Sent (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	mac_delay_stathandle = op_stat_reg ("ZigBee 802_15_4 MAC.Media Access Delay (sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	
	FOUT;
	}

void
wpan_csma_schedule_backoff ()
	{
	double  backoff_duration = 0.0;
	double  backoff_periods = 0.0;
	char  	message_str1 [255] = {'\0'};
	char  	message_str2 [255] = {'\0'};	
	
	FIN (wpan_csma_schedule_backoff ());
	
	if (num_backoffs != 0)
		{
		if (backoff_exponent+1 > WPANC_CSMA_MAX_BACKOFF_EXP)
			backoff_exponent = WPANC_CSMA_MAX_BACKOFF_EXP;
		else
			backoff_exponent = backoff_exponent+1;
		}
	
	// calculate the backoff duration which is a multiple of the backoff periods
	backoff_periods = floor (op_dist_uniform (pow (2.0, backoff_exponent) - 1));
	backoff_duration = backoff_periods* unit_backoff_period;
	
	backoff_evhandle = op_intrpt_schedule_self (op_sim_time () + backoff_duration, WPANC_CSMA_TIMER_EXPIRED);
	num_backoffs ++;
	
	if (op_prg_odb_ltrace_active ("wpan_mac") || op_prg_odb_ltrace_active ("wpan_mac_csma"))
		{
		sprintf (message_str1, "Backing off by %f (secs) corresponding to %f backoff periods.\n", backoff_duration, backoff_periods); 
		sprintf (message_str2, "\tPerforming backoff number %d.\n", num_backoffs);
		op_prg_odb_print_major (message_str1, message_str2, OPC_NIL, OPC_NIL);
		}

	FOUT;
	}

void
wpan_csma_notify_parent (int status)
	{
	FIN (wpan_cmsa_notify_parent (int status));
	
	if (status == WPANC_TX_FAILURE)
		modmem_ptr->retry_csma_trans_pkptr = pkptr;
	else
		modmem_ptr->retry_csma_trans_pkptr = OPC_NIL;
	
	op_intrpt_schedule_process (parent_prohandle, op_sim_time (), status);
	
	FOUT;
	}

int
wpan_csma_is_channel_free ()
	{
	double rx_power = 0.0;
	int channel_status;
	
	FIN (wpan_mac_is_channel_free ());
	
	rx_power = op_stat_local_read (0);
	
	if (rx_power > (modmem_ptr->rx_power_threshold/4.0))
		channel_status = OPC_FALSE;
	else
		channel_status = OPC_TRUE;
	
	FRET (channel_status);
	
	}

void
wpan_csma_stats_update ()
	{
	
	double pk_size;
		
	FIN (wpan_csma_stats_update (double pk_size));
	
	pk_size = (double) op_pk_total_size_get (pkptr);
		
	op_stat_write (gbl_sent_stathandle, pk_size);
	op_stat_write (gbl_sent_stathandle, 0.0);
	
	op_stat_write (sent_stathandle, pk_size);
	op_stat_write (sent_stathandle, 0.0);
	
	FOUT;	
	}


void
wpan_csma_send_packet ()
	{
	char message_str1 [255] = {'\0'};
	char message_str2 [255] = {'\0'};
	char message_str3 [255] = {'\0'};
	int  seq_number = WPANC_TX_SUCCESS;
	int* ack_enabled_ptr = OPC_NIL;
	
	FIN (wpan_csma_send_packet ());
	
	// Transmit the packet on the wireless medium and notify the parent process
	wpan_csma_stats_update ();
	wpan_csma_local_mac_delay_stats_update ();
	
	if (op_pk_fd_is_set (pkptr, WPANC_MAC_SEQ_NUM_FIELD_INDEX))
		op_pk_fd_get (pkptr, WPANC_MAC_SEQ_NUM_FIELD_INDEX, &seq_number);

	if (op_prg_odb_ltrace_active ("wpan_mac") || op_prg_odb_ltrace_active ("wpan_mac_csma"))
		{
		ack_enabled_ptr = (int*)  op_ima_obj_svar_get  (op_id_self (), "ack_enabled");
	
		if (*ack_enabled_ptr != 0)
			{			
			sprintf (message_str1, "Transmitting a packet with sequence number %d.\n",seq_number); 
			sprintf (message_str2, "\tExpecting an Acknowledgement back.\n");
			if (modmem_ptr->is_retransmission == OPC_TRUE)
				sprintf (message_str3, "\tData is a retransmission.\n");
			op_prg_odb_print_major (message_str1, message_str2, message_str3, OPC_NIL);
			}
		else
			{
			sprintf (message_str1, "Transmitting a packet.\n"); 
			op_prg_odb_print_major (message_str1, OPC_NIL, OPC_NIL, OPC_NIL);
			}
		}

	/* For coexistence with WLAN model. */
	op_pk_encap_flag_set (pkptr, OMSC_JAMMER_ENCAP_FLAG_INDEX);
	op_pk_send (pkptr, WIRELESS_STRM);

	wpan_csma_notify_parent (seq_number);
	
	FOUT;
	}

void
wpan_csma_pkt_drop ()
	{
	
	FIN (wpan_csma_pkt_drop ());
	
	op_pk_destroy (pkptr);
	
	if (op_ev_valid (backoff_evhandle))
		op_ev_cancel (backoff_evhandle);
	
	
	FOUT;
	}

void
wpan_csma_local_mac_delay_stats_update ()
	{
	double 	delay = 0.0;
	char 	message_str1 [255];
	
	FIN (wpan_csma_local_mac_delay_stats_update ());
	
	delay = op_sim_time () - op_pk_stamp_time_get (pkptr);
	
	if (op_prg_odb_ltrace_active ("wpan_mac") || op_prg_odb_ltrace_active ("wpan_mac_csma"))
		{
		sprintf (message_str1, "MAC delay for this transmission determined to be %f.\n", delay); 
		op_prg_odb_print_major (message_str1, OPC_NIL, OPC_NIL, OPC_NIL);
		}
	
	op_stat_write (mac_delay_stathandle, delay);
	op_stat_write (gbl_mac_delay_stathandle, delay);
	
	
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
	void csma_ca (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_csma_ca_init (int * init_block_ptr);
	void _op_csma_ca_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_csma_ca_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_csma_ca_alloc (VosT_Obtype, int);
	void _op_csma_ca_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
csma_ca (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (csma_ca ());

		{


		FSM_ENTER ("csma_ca")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "init", state0_enter_exec, "csma_ca [init enter execs]")
				FSM_PROFILE_SECTION_IN ("csma_ca [init enter execs]", state0_enter_exec)
				{
				wpan_csma_init ();
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"csma_ca")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "csma_ca [init exit execs]")


			/** state (init) transition processing **/
			FSM_PROFILE_SECTION_IN ("csma_ca [init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (BACKOFF_TIMER_EXPIRED)
			FSM_TEST_COND (NODE_FAILURE || PAN_LOST)
			FSM_TEST_COND (op_intrpt_type() == OPC_INTRPT_RECOVER)
			FSM_TEST_LOGIC ("init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "BACKOFF_TIMER_EXPIRED", "", "init", "cca", "tr_0", "csma_ca [init -> cca : BACKOFF_TIMER_EXPIRED / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, wpan_csma_pkt_drop ();, "NODE_FAILURE || PAN_LOST", "wpan_csma_pkt_drop ()", "init", "idle", "tr_9", "csma_ca [init -> idle : NODE_FAILURE || PAN_LOST / wpan_csma_pkt_drop ()]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "op_intrpt_type() == OPC_INTRPT_RECOVER", "", "init", "idle", "tr_14", "csma_ca [init -> idle : op_intrpt_type() == OPC_INTRPT_RECOVER / ]")
				}
				/*---------------------------------------------------------*/



			/** state (cca) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "cca", state1_enter_exec, "csma_ca [cca enter execs]")

			/** state (cca) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "cca", "csma_ca [cca exit execs]")


			/** state (cca) transition processing **/
			FSM_PROFILE_SECTION_IN ("csma_ca [cca trans conditions]", state1_trans_conds)
			FSM_INIT_COND (CH_FREE)
			FSM_TEST_COND (!CH_FREE)
			FSM_TEST_LOGIC ("cca")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "CH_FREE", "", "cca", "transmit", "tr_1", "csma_ca [cca -> transmit : CH_FREE / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, wpan_csma_schedule_backoff ();, "!CH_FREE", "wpan_csma_schedule_backoff ()", "cca", "backoff", "tr_2", "csma_ca [cca -> backoff : !CH_FREE / wpan_csma_schedule_backoff ()]")
				}
				/*---------------------------------------------------------*/



			/** state (transmit) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "transmit", state2_enter_exec, "csma_ca [transmit enter execs]")
				FSM_PROFILE_SECTION_IN ("csma_ca [transmit enter execs]", state2_enter_exec)
				{
				wpan_csma_send_packet ();
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (transmit) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "transmit", "csma_ca [transmit exit execs]")


			/** state (transmit) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "transmit", "idle", "tr_7", "csma_ca [transmit -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (backoff) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "backoff", state3_enter_exec, "csma_ca [backoff enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"csma_ca")


			/** state (backoff) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "backoff", "csma_ca [backoff exit execs]")


			/** state (backoff) transition processing **/
			FSM_PROFILE_SECTION_IN ("csma_ca [backoff trans conditions]", state3_trans_conds)
			FSM_INIT_COND (BACKOFF_TIMER_EXPIRED && CH_FREE)
			FSM_TEST_COND (BACKOFF_TIMER_EXPIRED && !CH_FREE && !BACKOFF_LIMIT_REACHED)
			FSM_TEST_COND (BACKOFF_TIMER_EXPIRED && !CH_FREE && BACKOFF_LIMIT_REACHED)
			FSM_TEST_COND (NODE_FAILURE || PAN_LOST)
			FSM_TEST_COND (op_intrpt_type() == OPC_INTRPT_RECOVER)
			FSM_TEST_LOGIC ("backoff")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "BACKOFF_TIMER_EXPIRED && CH_FREE", "", "backoff", "transmit", "tr_3", "csma_ca [backoff -> transmit : BACKOFF_TIMER_EXPIRED && CH_FREE / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, wpan_csma_schedule_backoff ();, "BACKOFF_TIMER_EXPIRED && !CH_FREE && !BACKOFF_LIMIT_REACHED", "wpan_csma_schedule_backoff ()", "backoff", "backoff", "tr_4", "csma_ca [backoff -> backoff : BACKOFF_TIMER_EXPIRED && !CH_FREE && !BACKOFF_LIMIT_REACHED / wpan_csma_schedule_backoff ()]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, wpan_csma_notify_parent (WPANC_TX_FAILURE);, "BACKOFF_TIMER_EXPIRED && !CH_FREE && BACKOFF_LIMIT_REACHED", "wpan_csma_notify_parent (WPANC_TX_FAILURE)", "backoff", "idle", "tr_5", "csma_ca [backoff -> idle : BACKOFF_TIMER_EXPIRED && !CH_FREE && BACKOFF_LIMIT_REACHED / wpan_csma_notify_parent (WPANC_TX_FAILURE)]")
				FSM_CASE_TRANSIT (3, 4, state4_enter_exec, wpan_csma_pkt_drop ();, "NODE_FAILURE || PAN_LOST", "wpan_csma_pkt_drop ()", "backoff", "idle", "tr_8", "csma_ca [backoff -> idle : NODE_FAILURE || PAN_LOST / wpan_csma_pkt_drop ()]")
				FSM_CASE_TRANSIT (4, 4, state4_enter_exec, ;, "op_intrpt_type() == OPC_INTRPT_RECOVER", "", "backoff", "idle", "tr_13", "csma_ca [backoff -> idle : op_intrpt_type() == OPC_INTRPT_RECOVER / ]")
				}
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "idle", state4_enter_exec, "csma_ca [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"csma_ca")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "idle", "csma_ca [idle exit execs]")


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("csma_ca [idle trans conditions]", state4_trans_conds)
			FSM_INIT_COND (INVOKED)
			FSM_TEST_COND (NODE_FAILURE || PAN_LOST)
			FSM_TEST_COND (NODE_RECOVERY)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "INVOKED", "", "idle", "init", "tr_6", "csma_ca [idle -> init : INVOKED / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "NODE_FAILURE || PAN_LOST", "", "idle", "idle", "tr_10", "csma_ca [idle -> idle : NODE_FAILURE || PAN_LOST / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "NODE_RECOVERY", "", "idle", "idle", "tr_12", "csma_ca [idle -> idle : NODE_RECOVERY / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"csma_ca")
		}
	}




void
_op_csma_ca_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_csma_ca_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_csma_ca_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_csma_ca_svar function. */
#undef num_backoffs
#undef modmem_ptr
#undef unit_backoff_period
#undef backoff_exponent
#undef parent_prohandle
#undef pkptr
#undef backoff_evhandle
#undef gbl_sent_stathandle
#undef gbl_mac_delay_stathandle
#undef sent_stathandle
#undef mac_delay_stathandle
#undef max_backoffs
#undef csma_init_performed

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_csma_ca_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_csma_ca_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (csma_ca)",
		sizeof (csma_ca_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_csma_ca_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	csma_ca_state * ptr;
	FIN_MT (_op_csma_ca_alloc (obtype))

	ptr = (csma_ca_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "csma_ca [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_csma_ca_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	csma_ca_state		*prs_ptr;

	FIN_MT (_op_csma_ca_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (csma_ca_state *)gen_ptr;

	if (strcmp ("num_backoffs" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_backoffs);
		FOUT
		}
	if (strcmp ("modmem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->modmem_ptr);
		FOUT
		}
	if (strcmp ("unit_backoff_period" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->unit_backoff_period);
		FOUT
		}
	if (strcmp ("backoff_exponent" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->backoff_exponent);
		FOUT
		}
	if (strcmp ("parent_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->parent_prohandle);
		FOUT
		}
	if (strcmp ("pkptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkptr);
		FOUT
		}
	if (strcmp ("backoff_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->backoff_evhandle);
		FOUT
		}
	if (strcmp ("gbl_sent_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_sent_stathandle);
		FOUT
		}
	if (strcmp ("gbl_mac_delay_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_mac_delay_stathandle);
		FOUT
		}
	if (strcmp ("sent_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sent_stathandle);
		FOUT
		}
	if (strcmp ("mac_delay_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_delay_stathandle);
		FOUT
		}
	if (strcmp ("max_backoffs" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_backoffs);
		FOUT
		}
	if (strcmp ("csma_init_performed" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->csma_init_performed);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

