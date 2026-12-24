/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_aal_sscop.pr.c (118691 bytes, 3499 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_aal_sscop.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_aal_sscop_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "ams_interfaces_v2.h"
#include "ams_atm_interfaces_v3.h"
#include "ams_atm_api.h"
#include "ams_atm_sim_attr_cache.h"
#include "ams_aal_interfaces.h"
#include <ams_sscop_defs.h>

/* Maximum number of outstanding Poll Data	*/
#define	AMSC_SSCOP_MAX_POLL_DATA	100	
#define	AMSC_SSCOP_MAX_STAT			67	

/* Interrupt codes that do not carry any significance	*/
#define AMSC_SSCOP_INTRPT_CODE_NULL	0

/* Useful Macros			*/
#define MOD2P24(x) ((x) & ((1 << 24)-1))

/* All sequence number operations are modulo 2^24	*/
#define INCMOD2P24(t) (t = ((t+1) & ((1 << 24)-1)))
#define INCMOD8(t)    (t = (t+1) & 255)

/* Modulo 2^24 arithmetic of transmitters use		*/
/* vt_ack-seq as the base reference while the 		*/
/* receivers use vr_receive_seq as the base ref.	*/
#define BASEREF(a,b) (((a)-(b)) & 0xffffff)
/* BASEREF(t, vt_ack_seq) */
#define BASEREF_TX(t)	(((t)-(vt_ack_seq)) & 0xffffff) 
/* BASEREF(t, vr_receive_seq) */
#define BASEREF_RX(t)	(((t)-(vr_receive_seq)) & 0xffffff) 
/* BASEREF(t, 0) */
#define BASEREF_TXP(t)	((t) & 0xffffff) 

/* Trace macros	*/
#define SSCOP_TRACE_ACTIVE(str)	op_prg_odb_ltrace_active (str)
#define SSCOP_TRACE_ALL			SSCOP_TRACE_ACTIVE ("sscop")
#define SSCOP_TRACE_RETRANS		SSCOP_TRACE_ACTIVE ("sscop_retrans")
#define SSCOP_TRACE_CONN		SSCOP_TRACE_ACTIVE ("sscop_connection")
	
#define	AA_Estab_Req		(current_event == AmsC_SSCOP_Event_AA_Estab_Req)
#define	AA_Estab_Ind		(current_event == AmsC_SSCOP_Event_AA_Estab_Ind)
#define	AA_Estab_Res		(current_event == AmsC_SSCOP_Event_AA_Estab_Res)
#define	AA_Estab_Con		(current_event == AmsC_SSCOP_Event_AA_Estab_Con)
#define	AA_Release_Req		(current_event == AmsC_SSCOP_Event_AA_Release_Req)
#define	AA_Release_Ind		(current_event == AmsC_SSCOP_Event_AA_Release_Ind)
#define	AA_Release_Con		(current_event == AmsC_SSCOP_Event_AA_Release_Con)
#define	AA_Data_Req			(current_event == AmsC_SSCOP_Event_AA_Data_Req)
#define	BGN					(current_event == AmsC_SSCOP_Event_BGN) 
#define	BGAK				(current_event == AmsC_SSCOP_Event_BGAK) 
#define	BGREJ				(current_event == AmsC_SSCOP_Event_BGREJ) 
#define	ERAK				(current_event == AmsC_SSCOP_Event_ERAK) 
#define	SD					(current_event == AmsC_SSCOP_Event_SD) 
#define	END					(current_event == AmsC_SSCOP_Event_END) 
#define	ENDAK				(current_event == AmsC_SSCOP_Event_ENDAK) 
#define Timer_NoResp_Expiry (current_event == AmsC_SSCOP_Event_Timer_NoResp_Expiry)


/* Procedure declarations		*/
static AmsT_SSCOP_Event		ams_sscop_ev_analyze (AmsT_Aal_Current_Ev_Info** cur_ev_info_pptr);
static void					ams_sscop_timer_stop (AmsT_SSCOP_Timer timer_type);
static void					ams_sscop_timer_start (AmsT_SSCOP_Timer timer_type);
static void					ams_sscop_data_xfer_timers_stop (void);
static Boolean				ams_sscop_timer_is_active (AmsT_SSCOP_Timer timer_type);
static void 				ams_sscop_label_A_sub_procs (void);
static void 				ams_sscop_label_B_sub_procs (void);
static void 				ams_sscop_label_D_sub_procs (void);
static void 				ams_sscop_label_F_sub_procs (void);
static void 				ams_sscop_label_G_sub_procs (int seq1, int seq2);
static void 				ams_sscop_label_H_sub_procs (void);
static void 				ams_sscop_label_I_sub_procs (int seq1, List* list_ptr, int in_poll_seq);
static void 				ams_sscop_label_J_sub_procs (int seq1, List* list_ptr, int in_poll_seq);
static void 				ams_sscop_label_K_sub_procs (int incoming_poll_seq);
static void 				ams_sscop_label_L_sub_procs (void);

static Packet*				ams_sscop_sd_pdu_create (Packet* msg_unit_pkptr, 
												AmsT_SSCOP_SD_Pdu_Params* sd_pdu_params_ptr);
static int					ams_sscop_stat_pdu_params_fd_size_compute (AmsT_SSCOP_STAT_Pdu_Params* stat_pdu_params_ptr);
static void					ams_sscop_pdu_send (AmsT_SSCOP_Pdu_Type pdu_type, void* pdu_params_ptr);
static void 				ams_sscop_pdu_to_lower_layer_send (Packet* pdu_pkptr);
static List*				ams_sscop_ustat_list_create (int elem1, int elem2);
static void					ams_sscop_signal_to_higher_layer_send (int signal, Packet* data_ptr);
static void					ams_sscop_ptc_mem_initialize (AmsT_Aal_Current_Ev_Info* ev_info_ptr);
static void					ams_sscop_trace (const char* msg_str, const char* msg_str2);
static void					ams_sscop_fatal_error (const char str1 [80], const char str2 [80]);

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
	Objid	                  		my_id                                           ;	/* * Storing self process. module and node data*  */
	Objid	                  		my_node_id                                      ;	/* Self node id  */
	Prohandle	              		my_prohandle                                    ;	/* Self process handle  */
	int	                    		my_pro_id                                       ;	/* Seld process ID  */
	Objid	                  		higher_layer_module_id                          ;	/* * Connectivity information*  */
	int	                    		to_higher_layer_strm_index                      ;	/* Stream connecting to the higher layer (CC)  */
	char	                   		err_msg_str [128]                               ;	/* Standard message string identifying this process  */
	Prohandle*	             		aal_conn_prohandle_ptr                          ;	/* Handle of the AAL CPCS (SAR) process of thisconnection  */
	AmsT_SSCOP_State	       		proc_state                                      ;	/* State of the SSCOP process  */
	int	                    		vt_send_seq                                     ;	/* * State variables for the Transmitter part of SSCOP *  */
	                        		                                                	/* * Ref ITU-Q.2110 SSCOP, section 7.4*               */
	                        		                                                	/*                                                         */
	                        		                                                	/* Send state variable that stores the sequence number    */
	                        		                                                	/* next SDU to be transmitted for the first time         */
	int	                    		vt_poll_seq                                     ;	/* Current value of poll sequence number  */
	int	                    		vt_ack_seq                                      ;	/* Sequence number of the SD PDU expected to be   */
	                        		                                                	/* acknowledged.                          */
	int	                    		vt_poll_ack                                     ;	/* Sequence number of the next Stat Pdu to be received  */
	                        		                                                	/* sets the lower bound of the acceptable STAT PDUs    */
	int	                    		vt_max_send_seq                                 ;	/* sequence number of the first PDU not allowed by the  */
	                        		                                                	/* receiver. Upper edge of the credit window.         */
	int	                    		vt_poll_data                                    ;	/* The poll data state variable. Every time a SD PDU is  */
	                        		                                                	/* transmitted the state variable vt_poll_data (VT(PD))  */
	                        		                                                	/* is incremented. Once VT (PD) reaches max PD a POLL   */
	                        		                                                	/* PDU is transmitted and the VT (PD) is reset.        */
	int	                    		vt_max_poll_data                                ;	/* Once vt_poll_data reaches vt_max_poll_data a POLL  */
	                        		                                                	/* PDU is transmitted and vt_poll_data is reset.     */
	int	                    		vt_cc                                           ;	/* Number of unacked connection control PDUs. E.g., BGN  */
	                        		                                                	/* END, ENDAK etc.                             */
	int	                    		vt_max_cc                                       ;	/* Maximum number of unacked connection control PDUs allowed  */
	int	                    		vt_conn_seq                                     ;	/* Connection sequence state variable  */
	int	                    		vr_receive_seq                                  ;	/* * Receiver side state variables*                */
	                        		                                                	/*                                                       */
	                        		                                                	/* Sequence number of the next in sequence PDU expected  */
	                        		                                                	/* to be received.                             */
	int	                    		vr_highest_seq                                  ;	/* Sequence number of the next highest expected PDU  */
	int	                    		vr_max_receive_seq                              ;	/* Sequence number of the first PDU not allowed by the  */
	                        		                                                	/* receiving side. Upper edge of the receive window    */
	int	                    		vr_conn_seq                                     ;	/* Receiver Connection sequence                    */
	                        		                                                	/* VJ: There has to be only one of sequence number for   */
	                        		                                                	/* the CC PDUs. The transmitter portion already has one  */
	                        		                                                	/* It may not be required to maintain one for Rx too     */
	int	                    		max_stat                                        ;	/* Maximum number of elements that can be sent in a STAT PDU  */
	                        		                                                	/* The STAT and USTAT PDU parameter contain a list. max_stat  */
	                        		                                                	/* is the maximum allowed size of that list              */
	AmsT_SSCOP_Queue_Handle			trans_queue                                     ;	/* Transmission Queue - for SD PDUs waiting to be sent  */
	AmsT_SSCOP_Queue_Handle			trans_buf                                       ;	/* Transmission buffer - For SD PDUs waiting to be ACKed  */
	AmsT_SSCOP_Queue_Handle			retrans_queue                                   ;	/* retransmission queue- for SD PDUs waiting to be retransmitted  */
	AmsT_SSCOP_Queue_Handle			receive_buf                                     ;	/* Receive buffer - At the receiving side for resequencing of  */
	                        		                                                	/* of the SD PDUs.                                  */
	Evhandle	               		timer_poll_evh                                  ;	/* Timer Poll evhandle  */
	double	                 		timer_poll_value                                ;	/* Value of Timer POLL  */
	Evhandle	               		timer_noresp_evh                                ;	/* Timer NoResponse evhandle  */
	double	                 		timer_noresp_value                              ;	/* Value of Timer NoResponse  */
	Evhandle	               		timer_idle_evh                                  ;	/* Timer Idle evhandle  */
	double	                 		timer_idle_value                                ;	/* Value of Timer IDLE  */
	Evhandle	               		timer_keepalive_evh                             ;	/* Timer KeepAlive evhandle  */
	double	                 		timer_keepalive_value                           ;	/* Value of Timer KeepAlive  */
	Evhandle	               		timer_cc_evh                                    ;	/* Timer CC evhandle  */
	double	                 		timer_cc_value                                  ;	/* Value of Timer CC  */
	AtmT_Connection_Handle	 		atm_connection_handle                           ;	/* Handle to the connection for which the SSCOP services have been  */
	                        		                                                	/* requested                                                        */
	AmsT_Aal_Current_Ev_Info*			to_aal_conn_ev_info_ptr                         ;	/* ev info to pass information to aal conn process while sending  */
	                        		                                                	/* SSCOP PDUs                                                     */
	Boolean	                		sd_pdu_queued_up                                ;	/* Flag indicating if an SD PDU is available for   */
	                        		                                                	/* either transmission or retransmission         */
	Boolean	                		ams_sscop_clear_buffers                         ;	/* Flag to indicate whether the SSCOP buffers have to be cleared  */
	Boolean	                		credit                                          ;	/* Status of credit  */
	Boolean	                		poll_after_retrans                              ;	/* A state variable that indicate whether this node would poll after  */
	                        		                                                	/* retranmission                                                      */
	Boolean	                		sscop_sim_eff_mode_enabled                      ;	/* Status of simuation efficiency mode for SSCOP.         */
	                        		                                                	/* This mode prevents periodic transmission of POLL PDUs  */
	                        		                                                	/* by the transmitting side and subsequent transmission   */
	                        		                                                	/* of STAT PDUs from the receiver. In this mode SSCOP     */
	                        		                                                	/* will be able to detect loss of connectivity to the     */
	                        		                                                	/* neighbor only if there is no reply for a POLL PDU.     */
	Boolean	                		timer_idle_active                               ;	/* Status of timer_IDLE. When the simulation efficiency mode is      */
	                        		                                                	/* enabled the timer IDLE is actually not started. Only the status   */
	                        		                                                	/* is set to ACTIVE. This is same as setting the timer to INFINITY,  */
	                        		                                                	/* but using a flag to indicate the status is more efficient than    */
	                        		                                                	/* scheduling the timer to expire at time INFINITY.                  */
	} ams_aal_sscop_state;

#define my_id                   		op_sv_ptr->my_id
#define my_node_id              		op_sv_ptr->my_node_id
#define my_prohandle            		op_sv_ptr->my_prohandle
#define my_pro_id               		op_sv_ptr->my_pro_id
#define higher_layer_module_id  		op_sv_ptr->higher_layer_module_id
#define to_higher_layer_strm_index		op_sv_ptr->to_higher_layer_strm_index
#define err_msg_str             		op_sv_ptr->err_msg_str
#define aal_conn_prohandle_ptr  		op_sv_ptr->aal_conn_prohandle_ptr
#define proc_state              		op_sv_ptr->proc_state
#define vt_send_seq             		op_sv_ptr->vt_send_seq
#define vt_poll_seq             		op_sv_ptr->vt_poll_seq
#define vt_ack_seq              		op_sv_ptr->vt_ack_seq
#define vt_poll_ack             		op_sv_ptr->vt_poll_ack
#define vt_max_send_seq         		op_sv_ptr->vt_max_send_seq
#define vt_poll_data            		op_sv_ptr->vt_poll_data
#define vt_max_poll_data        		op_sv_ptr->vt_max_poll_data
#define vt_cc                   		op_sv_ptr->vt_cc
#define vt_max_cc               		op_sv_ptr->vt_max_cc
#define vt_conn_seq             		op_sv_ptr->vt_conn_seq
#define vr_receive_seq          		op_sv_ptr->vr_receive_seq
#define vr_highest_seq          		op_sv_ptr->vr_highest_seq
#define vr_max_receive_seq      		op_sv_ptr->vr_max_receive_seq
#define vr_conn_seq             		op_sv_ptr->vr_conn_seq
#define max_stat                		op_sv_ptr->max_stat
#define trans_queue             		op_sv_ptr->trans_queue
#define trans_buf               		op_sv_ptr->trans_buf
#define retrans_queue           		op_sv_ptr->retrans_queue
#define receive_buf             		op_sv_ptr->receive_buf
#define timer_poll_evh          		op_sv_ptr->timer_poll_evh
#define timer_poll_value        		op_sv_ptr->timer_poll_value
#define timer_noresp_evh        		op_sv_ptr->timer_noresp_evh
#define timer_noresp_value      		op_sv_ptr->timer_noresp_value
#define timer_idle_evh          		op_sv_ptr->timer_idle_evh
#define timer_idle_value        		op_sv_ptr->timer_idle_value
#define timer_keepalive_evh     		op_sv_ptr->timer_keepalive_evh
#define timer_keepalive_value   		op_sv_ptr->timer_keepalive_value
#define timer_cc_evh            		op_sv_ptr->timer_cc_evh
#define timer_cc_value          		op_sv_ptr->timer_cc_value
#define atm_connection_handle   		op_sv_ptr->atm_connection_handle
#define to_aal_conn_ev_info_ptr 		op_sv_ptr->to_aal_conn_ev_info_ptr
#define sd_pdu_queued_up        		op_sv_ptr->sd_pdu_queued_up
#define ams_sscop_clear_buffers 		op_sv_ptr->ams_sscop_clear_buffers
#define credit                  		op_sv_ptr->credit
#define poll_after_retrans      		op_sv_ptr->poll_after_retrans
#define sscop_sim_eff_mode_enabled		op_sv_ptr->sscop_sim_eff_mode_enabled
#define timer_idle_active       		op_sv_ptr->timer_idle_active

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_aal_sscop_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_aal_sscop_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_sscop_sv_init ()
	{
	AalT_Ptc*		ptc_mem_ptr = OPC_NIL;
	Objid			sscop_timers_objid;
	Objid			sscop_timers_row_id;
	int				to_higher_layer_strm_id;

	/** Initialize data regarding self (process and	**/
	/** node) and other data elements required		**/
	FIN (ams_sscop_sv_init ())

	my_prohandle 	= op_pro_self ();
	my_pro_id	 	= op_pro_id (my_prohandle);
	my_id			= op_id_self ();
	my_node_id		= op_topo_parent (my_id);

	/* Standard prelude to sim_end error messages	*/
	sprintf (err_msg_str, "Error in process %d (ams_aal_sscop)", my_pro_id);
	
	/* Get a handle on the parent child memory. This memory serves as the 		*/
	/* communication mechanism between the parent and child processes.			*/
	ptc_mem_ptr = (AalT_Ptc*) op_pro_parmem_access ();

	/* Retrive the connectivity information										*/
	higher_layer_module_id = ptc_mem_ptr->apl_module_id;

	/* Stream index connecting AAL and the higher layer							*/
	to_higher_layer_strm_id = op_topo_connect (my_id, higher_layer_module_id, OPC_OBJTYPE_STRM, 0);
	op_ima_obj_attr_get (to_higher_layer_strm_id, "src stream", &to_higher_layer_strm_index);

	/* Store handle of this connection which requires SSCOP services 			*/
	atm_connection_handle = ptc_mem_ptr->atm_conn_handle;
	op_ici_attr_get (ptc_mem_ptr->aal_handle_iciptr, "aal prohandle",   &aal_conn_prohandle_ptr);
	op_ici_attr_set (ptc_mem_ptr->aal_handle_iciptr, "sscop prohandle", &my_prohandle);

	/* Create and retain the parent child memory	*/
	/* required for communication with the AAL conn	*/
	/* process.										*/
	to_aal_conn_ev_info_ptr = (AmsT_Aal_Current_Ev_Info *)
		op_prg_mem_alloc (sizeof (AmsT_Aal_Current_Ev_Info));

	/* Initialize the receive window, maxCC, maxPD 	*/
	/* and maxStat state variables					*/
	op_ima_obj_attr_get (ptc_mem_ptr->sscop_parms_objid, "Timers", &sscop_timers_objid);
	sscop_timers_row_id = op_topo_child (sscop_timers_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (ptc_mem_ptr->sscop_parms_objid, "Receive Window Size", &vr_max_receive_seq);
	op_ima_obj_attr_get (ptc_mem_ptr->sscop_parms_objid, "Max CC Transmissions", &vt_max_cc);
	op_ima_obj_attr_get (ptc_mem_ptr->sscop_parms_objid, "Max Poll Data", 	&vt_max_poll_data);
	op_ima_obj_attr_get (ptc_mem_ptr->sscop_parms_objid, "Max Stat", 		&max_stat);

	/* Initialize the timer values					*/
	op_ima_obj_attr_get (sscop_timers_row_id, "Timer Poll", 			&timer_poll_value);
	op_ima_obj_attr_get (sscop_timers_row_id, "Timer Idle", 			&timer_idle_value);
	op_ima_obj_attr_get (sscop_timers_row_id, "Timer CC", 			&timer_cc_value);
	op_ima_obj_attr_get (sscop_timers_row_id, "Timer Keep Alive", 	&timer_keepalive_value);
	op_ima_obj_attr_get (sscop_timers_row_id, "Timer No Response", 	&timer_noresp_value);
	
	/* Intialization of connection sequence 		*/
	vt_conn_seq = 0;
	vr_conn_seq = 0;

	/* Initialize the queues						*/
	trans_queue 	= op_prg_list_create ();
	trans_buf		= op_prg_list_create ();
	retrans_queue 	= op_prg_list_create ();
	receive_buf 	= op_prg_list_create ();

	/* Set poll after retrans to FALSE				*/
	poll_after_retrans = OPC_FALSE;
	
	/* Check the status of SSCOP Efficiency mode   	*/
	sscop_sim_eff_mode_enabled = ams_atm_sscop_sim_eff_sim_attr_get (OPC_FALSE);
	
	/* Initialize the status of the timer IDLE flag	*/
	timer_idle_active = OPC_FALSE;

	FOUT;
	}

AmsT_SSCOP_Event
ams_sscop_ev_analyze (AmsT_Aal_Current_Ev_Info** cur_ev_info_pptr)
	{
	int 					invoke_mode = OPC_PROINV_ERROR;
	AmsT_SSCOP_Pdu_Type		pdu_type = AmsC_SSCOP_Pdu_Type_None;
	int						incoming_primitive = 0;	
	Prohandle				invoker_prohandle;
	AmsT_Aal_Current_Ev_Info* cur_ev_info_ptr = OPC_NIL;
	char					err_str [80];

	/** Analyzes the current event and returns the	**/
	/** the type of the event that has occurred		**/
	FIN (ams_sscop_ev_analyze (AmsT_Aal_Current_Ev_Info** cur_ev_info_pptr))

	/* Initialize the error string					*/
	strcpy (err_str, "In procedure ams_sscop_ev_analyze");

	/* Two types of invocations are possible 		*/
	/* 1. Indirect Invocation - by either aal_disp  */
	/*	  aal_conn (SAR process)					*/
	/* 2. Direct Invocation on timer expiry			*/
	invoker_prohandle = op_pro_invoker (my_prohandle, &invoke_mode);

	switch (invoke_mode)
		{
		case OPC_PROINV_DIRECT:
			{
			/* A direct invocation is timer interrupt	*/
			/* The event type should be the timer code	*/
			/* which is also the interrupt code			*/
			*cur_ev_info_pptr = OPC_NIL;
			FRET ((AmsT_SSCOP_Event) op_intrpt_code ());
			}

		case OPC_PROINV_INDIRECT:
			{
			/* It can be an invocation by aal_conn on	*/
			/* receiving a complete SSCOP PDU or by 	*/
			/* aal_disp on receiving higher layer signal*/
			/* In either case the current_ev_ptr will 	*/
			/* contain valid data.						*/
			cur_ev_info_ptr = (AmsT_Aal_Current_Ev_Info*) op_pro_argmem_access ();
			*cur_ev_info_pptr = cur_ev_info_ptr;
			if (cur_ev_info_ptr == OPC_NIL)
				{
				ams_sscop_fatal_error (err_str, "No valid argument memory received from invoker");
				}

			if (cur_ev_info_ptr->intrpt_src == my_id)
				{
				/* A complete SSCOP PDU is received.	*/
				/* Retrieve the PDU type				*/
				if (op_pk_nfd_get (cur_ev_info_ptr->intrpt_data, "PDU Type", 
									&pdu_type) == OPC_COMPCODE_FAILURE)
					{
					ams_sscop_fatal_error (err_str, " Unable to retrieve PDU Type from SSCOP PDU");
					}

				/* Return the retrieved PDU type 		*/
				FRET ((AmsT_SSCOP_Event)pdu_type);
				}
			else
				{
				/* Invocation by aal_disp. intrpt_ici  	*/
				/* contains signal from higher layer.	*/
				if (op_ici_attr_get (cur_ev_info_ptr->intrpt_ici, "primitive",
								 &incoming_primitive) == OPC_COMPCODE_FAILURE)
					{
					ams_sscop_fatal_error (err_str, " Unable to retrieve PDU Type from SSCOP PDU");
					}
			
				/* Return the primitive as the ev type	*/
				FRET ((AmsT_SSCOP_Event) incoming_primitive);
				}
			}

		default:		
			{
			/* Error condition							*/
			ams_sscop_fatal_error (err_str, "Invalid invocation mode");
			FRET ((AmsT_SSCOP_Event) -1);
			}
		/* End of switch								*/
		}

	/* End of procedure									*/
	}	
				 
/** Procedures for handling incoming PDUs in the 	**/
/** the data transfer state.						**/			
static void
ams_sscop_sd_pdu_receive (AmsT_Aal_Current_Ev_Info* current_ev_info_ptr)
	{
	Packet*		incoming_sd_pdu = OPC_NIL;
	Packet*		user_data = OPC_NIL;
	Packet*		sd_pdu_pkptr = OPC_NIL;
	AmsT_SSCOP_SD_Pdu_Params*		sd_pdu_params_ptr = OPC_NIL;
	AmsT_SSCOP_USTAT_Pdu_Params*	ustat_pdu_params_ptr = OPC_NIL;
	int			incoming_seq;

	/** Procedure for receiving an incoming SD PDU	**/
	/** in the data_xfer_ready state. As outlined 	**/
	/** in the SDL begining at sheet 40 of Figure 20**/
	/* of the recommendations (Q.2110)				**/
	FIN (ams_sscop_sd_pdu_receive (current_ev_info_ptr))

	/* Store the PDU that was just received			*/
	incoming_sd_pdu = (Packet*) current_ev_info_ptr->intrpt_data;

	/* Retrieve the field N(S) from the SD PDU header	*/
	op_pk_nfd_access (incoming_sd_pdu, "PDU Parameters", &sd_pdu_params_ptr);
	incoming_seq = sd_pdu_params_ptr->N_S;
	if (BASEREF_RX (incoming_seq) < BASEREF_RX (vr_max_receive_seq))
		{
		/* Note: Not required to normalize values	*/
		/* for equality comparisons.				*/
		if (incoming_seq == vr_receive_seq)
			{
			/* Retrive the payload packet from the SD PDU			*/
			op_pk_nfd_get (incoming_sd_pdu, "Information", &user_data);
			
			if (incoming_seq == vr_highest_seq)
				{
				/* Send the data to the higher layer	*/				
				ams_sscop_signal_to_higher_layer_send (AMSC_AA_DATA_Ind, user_data);

				/* Destroy the SD PDU that encapsulated	*/
				/* the application data.				*/
				op_pk_destroy (incoming_sd_pdu);

				/* Adjust the credit window			*/
				vr_highest_seq = vr_receive_seq = INCMOD2P24 (incoming_seq);

				/* Adjust the MAX receive Seq		*/
				vr_max_receive_seq = MOD2P24 (vr_receive_seq + vr_max_receive_seq);
				FOUT;
				}
			else
				{
				/* A gap in the sequence number has been filled	*/
				/* Send all the in-sequence received so far to	*/
				/* the application layer						*/
				sd_pdu_pkptr = incoming_sd_pdu;

				while (1)
					{
					/* Send the data to the higher layer	*/
					ams_sscop_signal_to_higher_layer_send (AMSC_AA_DATA_Ind, user_data);
					INCMOD2P24 (vr_receive_seq);

					/* Destroy the SD PDU that encapsulated	*/
					/* the application data.				*/
					op_pk_destroy (sd_pdu_pkptr);

					/* Adjust the MAX receive Seq		*/
					vr_max_receive_seq = MOD2P24 (vr_receive_seq + vr_max_receive_seq);

					/* Find the SD PDU from the receive buf	*/
					/* whose N(S) equals vr_receive_seq.	*/
					if (ams_sscop_queue_lookup (receive_buf, vr_receive_seq, &sd_pdu_pkptr,
								AMSC_SSCOP_ACTION_REMOVE_FROM_QUEUE) == OPC_COMPCODE_SUCCESS)
						{
						/* Retrieve the field N(S) from the SD PDU header	*/
						op_pk_nfd_get (sd_pdu_pkptr, "Information", &user_data);
						op_pk_nfd_access (sd_pdu_pkptr, "PDU Parameters", &sd_pdu_params_ptr);
						incoming_seq = sd_pdu_params_ptr->N_S;

						continue;
						}
					else
						{
						/* There is no SD in the rx buffer	*/
						/* with the required N(s).  Break	*/
						break;
						}	
					}
					
				FOUT;
				}
			}
		else
			{
			/* We have received an unexpected SD PDU		*/
			if (incoming_seq == vr_highest_seq)
				{
				/* queue up the data in the receive buffer	*/
				ams_sscop_queue_insert (receive_buf, incoming_sd_pdu);
				INCMOD2P24 (vr_highest_seq);
				FOUT;
				}
			else
				{
				if (BASEREF_RX (vr_highest_seq) < BASEREF_RX (incoming_seq))
					{
					/* Stire the SD PDU in the receive buf	*/
					ams_sscop_queue_insert (receive_buf, incoming_sd_pdu);

					/* Send out an ustat PDU				*/
					ustat_pdu_params_ptr = (AmsT_SSCOP_USTAT_Pdu_Params *) 
							ams_sscop_sup_pdu_params_create (AmsC_SSCOP_Pdu_Type_USTAT);

					/* Set the max receive seq and highest	*/
					/* insequence that was received			*/
					ustat_pdu_params_ptr->N_MR = vr_max_receive_seq;
					ustat_pdu_params_ptr->N_R  = vr_receive_seq;	
						 
					/* Create list to store list elements	*/
					ustat_pdu_params_ptr->elem_list_ptr = ams_sscop_ustat_list_create \
															(vr_highest_seq, incoming_seq);
					ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_USTAT, ustat_pdu_params_ptr);
					vr_highest_seq = INCMOD2P24 (incoming_seq);
					FOUT;
					}
				else
					{
					/* Check if this a PDU with this already*/
					/* in the receive buffer				*/
					if (ams_sscop_queue_lookup (receive_buf, incoming_seq, &sd_pdu_pkptr,
								AMSC_SSCOP_ACTION_LEAVE_IN_QUEUE) == OPC_COMPCODE_FAILURE)
						{
						ams_sscop_queue_insert (receive_buf, incoming_sd_pdu);
						FOUT;
						}
					else
						{
						/* Discard the incoming PDU			*/
						op_pk_destroy (sd_pdu_pkptr);

						/* Start error recovery procedures	*/
						ams_sscop_label_D_sub_procs ();
						FOUT;
						}
					}
				}				
			}					
		}
 	else
		{
		/* The received sequence number is greater than the	*/
		/* the Max receivable sequence number. The peer is	*/
		/* acting weird, send out a USTAT PDU and discard 	*/
		/* the data.										*/
		if (BASEREF_RX (vr_highest_seq) < BASEREF_RX (vr_max_receive_seq)) 
			{
			/* Send out an ustat PDU				*/
			ustat_pdu_params_ptr = (AmsT_SSCOP_USTAT_Pdu_Params *)
					ams_sscop_sup_pdu_params_create (AmsC_SSCOP_Pdu_Type_USTAT);

			/* Set the max receive seq and highest	*/				
			/* insequence that was received			*/
			ustat_pdu_params_ptr->N_MR = vr_max_receive_seq;
			ustat_pdu_params_ptr->N_R  = vr_receive_seq;	
			
			/* Create list to store list elements	*/
			ustat_pdu_params_ptr->elem_list_ptr = ams_sscop_ustat_list_create \
															(vr_highest_seq, vr_max_receive_seq);
			ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_USTAT, ustat_pdu_params_ptr);
			
			/* set VR(H) = VR(MR)	*/		
			vr_highest_seq = vr_max_receive_seq;
			FOUT;
			}
		else
			{
			FOUT;
			}
		}

	/* Function should not get here. It should have FOUTed	*/
	/* somewhere earlier in the procedure.					*/
	}

static void
ams_sscop_poll_pdu_receive (AmsT_Aal_Current_Ev_Info* current_ev_info_ptr)
	{
	Packet*						incoming_poll_pdu 	= OPC_NIL;
	AmsT_SSCOP_POLL_Pdu_Params*	poll_pdu_params_ptr = OPC_NIL;
	char						msg_str1 [80];
	int							incoming_seq	  	= OPC_INT_UNDEF;
	int							incoming_poll_seq 	= OPC_INT_UNDEF;

	/** Procedures that handles an incoming POLL PDU. 	**/
	/** Reference: Sheet 41 of Figure 20 of ITU Q.2110	**/
	FIN (ams_sscop_poll_pdu_receive (AmsT_Aal_Current_Ev_Info* current_ev_info_ptr));

	/* Retrieve the incoming PDU						*/ 
	incoming_poll_pdu = (Packet*) current_ev_info_ptr->intrpt_data;
	
	/* retrieve the information from the POLL PDU		*/
	op_pk_nfd_access (incoming_poll_pdu, "PDU Parameters", &poll_pdu_params_ptr);
	incoming_seq 		= poll_pdu_params_ptr->N_S;
	incoming_poll_seq	= poll_pdu_params_ptr->N_PS;

	if (SSCOP_TRACE_ALL)
		{
		sprintf (msg_str1, "Received POLL PDU. <N.(S) = %d>, <N.(PS) = %d>", 
							poll_pdu_params_ptr->N_S, poll_pdu_params_ptr->N_PS);
		ams_sscop_trace (msg_str1, OPC_NIL);
		}
 
	if (BASEREF_RX (vr_highest_seq) <= BASEREF_RX (incoming_seq))
		{
		if (BASEREF_RX (vr_max_receive_seq) < BASEREF_RX (incoming_seq))
			{
			vr_highest_seq = vr_max_receive_seq;
			}
		else
			{
			vr_highest_seq = incoming_seq;
			}

		ams_sscop_label_K_sub_procs (incoming_poll_seq);  
		}
	else
		{
		/* The highest sequence number outside the range */
		/* of the sequence number carried by the POLL PDU*/
		/* Reset the timers and start error recovery.	 */
		ams_sscop_label_D_sub_procs ();
		}
	
	FOUT;
	}
		 
static void
ams_sscop_ustat_pdu_receive (AmsT_Aal_Current_Ev_Info* current_ev_info_ptr)
	{
	Packet*	incoming_ustat_pdu	 = OPC_NIL;
	Packet*	sd_pdu_pkptr		 = OPC_NIL;
	int		incoming_receive_seq = 0;
	int		incoming_max_receive = 0;
	int		index_i				 = 0;
	int*	seq1_ptr 			 = OPC_NIL;
	int*	seq2_ptr 			 = OPC_NIL;
	int		seq1;
	int		seq2;
	List*	list_ptr = OPC_NIL;
	AmsT_SSCOP_USTAT_Pdu_Params*	ustat_pdu_params_ptr = OPC_NIL;

	/** Specifications on sheet 43 of figure 20	**/
	FIN (ams_sscop_ustat_pdu_receive ())

	incoming_ustat_pdu = (Packet*) current_ev_info_ptr->intrpt_data;
	op_pk_nfd_access (incoming_ustat_pdu, "PDU Parameters", &ustat_pdu_params_ptr);
	incoming_receive_seq = ustat_pdu_params_ptr->N_R;
	incoming_max_receive = ustat_pdu_params_ptr->N_MR;
	list_ptr			 = ustat_pdu_params_ptr->elem_list_ptr;
 
	/* Check the incoming sequence number against 	*/
	/* the outstanding ACK number and lesser than	*/
	/* the send_sequence number						*/
	if ((BASEREF_TX (vt_ack_seq) <= BASEREF_TX (incoming_receive_seq)) &&
		(BASEREF_TX (vt_send_seq) > BASEREF_TX (incoming_receive_seq)))
		{
		/* Remove the group of SD PDUs that have 	*/
		/* been acked.								*/
		for (index_i = vt_ack_seq; index_i <= (incoming_receive_seq - 1); index_i++)
			{
			/* Look up the transmission buffer for	*/
			/* an SD PDU with the required sequence	*/
			ams_sscop_queue_lookup (trans_buf, index_i, &sd_pdu_pkptr, 
									AMSC_SSCOP_ACTION_REMOVE_FROM_QUEUE);
			op_pk_destroy (sd_pdu_pkptr);
			}

		/* Adjust the ACK numbers expected		*/
		vt_ack_seq 		= incoming_receive_seq;
		vt_max_send_seq = incoming_max_receive;

		/* Retrieve list elements from the PDU	*/
		if (op_prg_list_size (list_ptr) == 2)
			{
			seq1_ptr = (int *) op_prg_list_access (list_ptr, 0);
			seq2_ptr = (int *) op_prg_list_access (list_ptr, 1);
			seq1	 = *seq1_ptr;
			seq2	 = *seq2_ptr;
			op_prg_list_free (list_ptr);
			}
		else
			{
			ams_sscop_fatal_error ("In function ams_sscop_ustat_pdu_receive",
								   "Not enough list elements in USTAT PDU");
			}

		if ((BASEREF_TX (vt_ack_seq) <= BASEREF_TX (seq1)) &&
			(BASEREF_TX (seq1) < BASEREF_TX (seq2))&&
			(BASEREF_TX (seq2) < BASEREF_TX (vt_send_seq)))
			{
			/* Go to Label G	*/
			ams_sscop_label_G_sub_procs (seq1, seq2);
			}
		else
			{
			/* Go to Label F	*/
			ams_sscop_label_F_sub_procs ();
			}
		}
	else
		{
		/* Go To Label F		*/
		ams_sscop_label_F_sub_procs ();
		}

	FOUT;
	}
  
static void
ams_sscop_stat_pdu_receive (AmsT_Aal_Current_Ev_Info* current_ev_info_ptr)
	{
	Packet*		incoming_stat_pdu = OPC_NIL;
	Packet*		sd_pdu_pkptr = OPC_NIL;
	int			incoming_receive_seq;
	int			incoming_max_receive_seq;
	int			incoming_poll_seq;
	int			index_i = 0;
	int			count_i ,count_j;
	int			seq1;
	int*		seq1_ptr = OPC_NIL;	
	List*		list_ptr = OPC_NIL;
	AmsT_SSCOP_STAT_Pdu_Params*	stat_pdu_params_ptr = OPC_NIL;

	/** Procedures involved in handling an incoming		**/
	/** STAT PDU. Specified on sheet 44 of figured 20	**/
	FIN (ams_sscop_stat_pdu_receive (AmsT_Aal_Current_Ev_Info_ptr))

	/* retrieve the incoming STAT PDU					*/	
	incoming_stat_pdu = (Packet*) current_ev_info_ptr->intrpt_data;	
	op_pk_nfd_access (incoming_stat_pdu, "PDU Parameters", &stat_pdu_params_ptr);
	incoming_receive_seq = stat_pdu_params_ptr->N_R;
	incoming_max_receive_seq = stat_pdu_params_ptr->N_MR;
	incoming_poll_seq	 = stat_pdu_params_ptr->N_PS;
	list_ptr			 = stat_pdu_params_ptr->elem_list_ptr;
 
	if (BASEREF_TXP (incoming_poll_seq) <= BASEREF_TXP (vt_poll_seq))
		{
		if ((BASEREF_TX (vt_ack_seq) <= BASEREF_TX (incoming_receive_seq)) &&
			(BASEREF_TX (incoming_receive_seq) <= BASEREF_TX (vt_send_seq)))	
			{
			for (index_i = vt_ack_seq; 
				 index_i < incoming_receive_seq; 
				 index_i = INCMOD2P24 (index_i))
				{
				if (ams_sscop_queue_lookup (trans_buf, index_i, &sd_pdu_pkptr,
					AMSC_SSCOP_ACTION_REMOVE_FROM_QUEUE) == OPC_COMPCODE_SUCCESS)
					{
					op_pk_destroy (sd_pdu_pkptr);
					}
				}
			/* Adjust the state variables				*/
			vt_ack_seq = incoming_receive_seq;
			vt_poll_ack = incoming_poll_seq;
			vt_max_send_seq = incoming_max_receive_seq;
			
			/* Get the elements list from the STAT PDU	*/
			count_i = op_prg_list_size (list_ptr);
			count_j = 0;
			if (count_i > 1)
				{
				seq1_ptr =  (int*) op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD);	
				seq1 	 = *seq1_ptr;
				op_prg_mem_free (seq1_ptr);
				count_i -= 1;

				if (BASEREF_TX (seq1) < BASEREF_TX (vt_send_seq))
					{
					/* Go To 'I'				*/
					ams_sscop_label_I_sub_procs (seq1, list_ptr, incoming_poll_seq);
					}
				else
					{
					/* Go To 'J'				*/
					ams_sscop_label_J_sub_procs (seq1, list_ptr, incoming_poll_seq);
					}
				}
			else
				{
				/* Go To 'L'					*/
				ams_sscop_label_L_sub_procs ();
				}
			}
		else
			{
			/* Go to 'H'						*/
			ams_sscop_label_H_sub_procs ();
			}
		}
	else
		{
		ams_sscop_data_xfer_timers_stop ();
		ams_sscop_label_D_sub_procs ();
		}

	FOUT;
	}
	
static void	
ams_sscop_prepare_recovery (void)	
	{
	FIN (ams_sscop_prepare_recovery ())

	ams_sscop_queue_reset (trans_queue);
	ams_sscop_queue_reset (trans_buf);
	ams_sscop_queue_reset (retrans_queue);
	
	FOUT;
	}
	
static void
ams_sscop_label_A_sub_procs (void)
	{
	/** Label 'A' on sheet 39 of figure 20  	**/
	FIN (ams_sscop_label_A_sub_procs ());

	/* POLL after Retrans is true and the 	*/
	/* retransmission queue is empty		*/
	INCMOD2P24 (vt_poll_seq);

	/* Send out a POLL PDU					*/
	ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_POLL, OPC_NIL);
	vt_poll_data = 0;
				
	/* Set timer POLL						*/
	ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);

	FOUT;
	}
	
static void
ams_sscop_label_B_sub_procs (void)
	{
	/** Label 'B' on sheet 39 of figure 20  	**/
	/** This whole section is defined as a		**/
	/** seperate function to avoid duplicating	**/
	/** the code specified under this label		**/
	FIN (ams_sscop_label_B_sub_procs ());

	vt_poll_data ++;	
	if (ams_sscop_timer_is_active (AmsC_SSCOP_Timer_POLL))
		{
		if (vt_poll_data >= vt_max_poll_data)
			{
			/* Just fall through to label A */	
			ams_sscop_label_A_sub_procs ();
			}
		else
			{
			/* Return out of the function	*/
			FOUT;															
			}
		}
	else
		{
		/* Timer POLL is not active. Check 	*/
		/* the status of timer_IDLE 		*/ 
		if (ams_sscop_timer_is_active (AmsC_SSCOP_Timer_IDLE))
			{
			/* Reset the Timer_IDLE			*/ 
			ams_sscop_timer_stop (AmsC_SSCOP_Timer_IDLE);
							
			/* Start the No Response timer	*/
			ams_sscop_timer_start (AmsC_SSCOP_Timer_NO_RESPONSE);
			}
		else
			{
			/* Timer Idle is not active		*/
			/* Reset the keepAlive timer	*/
			ams_sscop_timer_stop (AmsC_SSCOP_Timer_KEEP_ALIVE);
			}

		/* Check if outstanding POLL data 	*/
		/* is greater than max_poll_data	*/
		if (vt_poll_data >= AMSC_SSCOP_MAX_POLL_DATA)
			{
			/* Fall through to label A		*/
			ams_sscop_label_A_sub_procs ();
			}
		else
			{
			/* Set timer POLL				*/
			ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);

			/* Exit out of the function		*/
			FOUT;
			}
		}

	FOUT;
	}

static void
ams_sscop_label_D_sub_procs (void)
	{
	/** Label 'D' on sheet 41 of figure 20  	**/
	FIN (ams_sscop_label_D_sub_procs ());
	
	/* Adjust the state variables			*/
	vt_cc = 1;
	INCMOD8 (vt_conn_seq);

	/* Initialize the VR (MR)				*/
	vr_max_receive_seq = 0;
	ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
	ams_sscop_prepare_recovery ();
	ams_sscop_timer_start (AmsC_SSCOP_Timer_CC);

	FOUT;
	}

static void
ams_sscop_label_F_sub_procs (void)
	{
	/** Label 'F' on sheet 43 of figure 20	**/
	FIN (ams_sscop_label_F_sub_procs ())
	
	/* Prepare for error recovery 	*/
	ams_sscop_data_xfer_timers_stop ();

	/* Go to label D procs			*/
	ams_sscop_label_D_sub_procs ();

	FOUT;
	}

static void
ams_sscop_label_G_sub_procs (int seq1, int seq2)
	{
	Packet* 	sd_pdu_pkptr = OPC_NIL;

	/** Label 'G' on sheet 43 of figure 20	**/
	FIN (ams_sscop_label_G_sub_procs ());

	/* lookup in the transmission queue for */
	/* a SD PDU with N(S) == seq1			*/
	while (ams_sscop_queue_lookup (trans_buf, seq1, &sd_pdu_pkptr,
			AMSC_SSCOP_ACTION_LEAVE_IN_QUEUE) == OPC_COMPCODE_SUCCESS)
		{
		/* We found the SD PDU that has to 	*/
		/* retransmitted. Put the PDU in the*/
		/* retransmission queue				*/
		ams_sscop_queue_insert (retrans_queue, op_pk_copy (sd_pdu_pkptr));
		
		/* Increment the seq1				*/
		++seq1;
		seq1 = MOD2P24 (seq1);
		if (seq1 == seq2)
			{
			FOUT;
			}
		else 
			continue;	
		}

	/* SD PDU with seq1 as N(S) is not in 	*/
	/* transmission buffer					*/
	ams_sscop_label_F_sub_procs ();

	FOUT;
	}

static void
ams_sscop_label_H_sub_procs (void)
	{
	/** label 'H' sheet 44 of figure 20 	**/
	FIN (ams_sscop_label_H_sub_procs ())

	/* Reset the data transfer timers		*/
	ams_sscop_data_xfer_timers_stop ();
	ams_sscop_label_D_sub_procs ();
	FOUT;
	}

static void
ams_sscop_label_I_sub_procs (int seq1, List* list_ptr, int incoming_poll_seq)
	{
	int 		count = 0;
	int*		seq2_ptr	 = OPC_NIL;
	int			seq2;
	Packet*		sd_pdu_pkptr = OPC_NIL;
	Packet*		temp_pkptr 	 = OPC_NIL;
	AmsT_SSCOP_SD_Pdu_Params*	sd_pdu_params_ptr = OPC_NIL;
	int			stored_sd_poll_seq;
	
	/** Label I sheet 45 of figure 20		**/
	FIN (ams_sscop_label_I_sub_procs ())

	seq2_ptr = (int*) op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD);
	seq2	 = *seq2_ptr;
	op_prg_mem_free (seq2_ptr);
	if ((BASEREF_TX (seq1) < BASEREF_TX (seq2)) &&
		(BASEREF_TX (seq2) <= BASEREF_TX (vt_send_seq)))
		{
		while (ams_sscop_queue_lookup (trans_buf, seq1, &sd_pdu_pkptr, 
				AMSC_SSCOP_ACTION_LEAVE_IN_QUEUE) == OPC_COMPCODE_SUCCESS)
			{
			op_pk_nfd_access (sd_pdu_pkptr, "PDU Parameters", &sd_pdu_params_ptr);
			stored_sd_poll_seq = sd_pdu_params_ptr->N_PS;

			if ((BASEREF_TXP (stored_sd_poll_seq) < BASEREF_TXP (incoming_poll_seq)) &&
				(BASEREF_TXP (incoming_poll_seq) <= BASEREF_TXP (vt_poll_seq)))
				{
				if (ams_sscop_queue_lookup (retrans_queue, seq1, &temp_pkptr,
					AMSC_SSCOP_ACTION_LEAVE_IN_QUEUE) == OPC_COMPCODE_FAILURE)
					{
					/* Queue the SD PDU in the retransmission queue	*/
					ams_sscop_queue_insert (retrans_queue, sd_pdu_pkptr);
					count += 1;
					sd_pdu_queued_up = OPC_TRUE;

					/* Update the stored SD PDU's PS (time stamp)	*/
					sd_pdu_params_ptr->N_PS = vt_poll_seq;
					}

				}
			
			/* The SD PDU is still in the transmission buffer	*/
			/* just increment seq1.								*/	
			++seq1;
			seq1 = MOD2P24 (seq1);

			if (seq1 == seq2)
				{
				/* Go to 'J'	*/
				ams_sscop_label_J_sub_procs (seq1, list_ptr, incoming_poll_seq);
				FOUT;
				}
			else
				continue;

			/* End of while loop	*/
			}

		/* Go to 'H'		*/
		ams_sscop_label_H_sub_procs ();
		}
	else
		{
		/* Go to 'H'			*/
		ams_sscop_label_H_sub_procs ();
		}
	
	FOUT;
	}

static void
ams_sscop_label_J_sub_procs (int seq1, List* list_ptr, int incoming_poll_seq)
	{
	int		seq2;
	int*	seq2_ptr;
	Packet*	sd_pdu_pkptr = OPC_NIL;

	/** label 'J' from sheet 45 of figure 20	**/
	FIN (ams_sscop_label_J_sub_procs (seq1, list_ptr))

	if (op_prg_list_size (list_ptr) > 0)
		{
		seq2_ptr = (int*) op_prg_list_remove (list_ptr, OPC_LISTPOS_HEAD);
		seq2	 = *seq2_ptr;
		op_prg_mem_free (seq2_ptr);

		if ((BASEREF_TX (seq1) < BASEREF_TX (seq2)) &&
			(BASEREF_TX (seq2) <= BASEREF_TX (vt_send_seq)))
			{
			while (seq1 != seq2)
				{
				if (ams_sscop_clear_buffers == OPC_TRUE)
					{
					/* Remove SD with N(S) == seq1 from	*/
					/* transmission buffer				*/
					ams_sscop_queue_lookup (trans_buf, seq1, &sd_pdu_pkptr,
						AMSC_SSCOP_ACTION_REMOVE_FROM_QUEUE);

					}

				/* Increment seq1			*/
				++seq1;
				seq1 = MOD2P24 (seq1);
				}

			if (op_prg_list_size (list_ptr) > 0)
				{
				/* Go To 'I'	*/		
				ams_sscop_label_I_sub_procs (seq1, list_ptr, incoming_poll_seq);
				}	
			}
		else
			{
			/* Go To 'H'		*/
			ams_sscop_label_H_sub_procs ();
			}
		}
	else
		{
		/* Go to 'L'		*/
		ams_sscop_label_L_sub_procs ();
		}
	
	FOUT;
	}

static void
ams_sscop_label_L_sub_procs (void)
	{
	/** Label 'L' from sheet 46 of figure 51	**/
	FIN (ams_sscop_label_L_sub_procs ())
	
	if ((BASEREF_TX (vt_send_seq) < BASEREF_TX (vt_max_send_seq)) &&
		(credit == OPC_FALSE))
		{
		credit = OPC_TRUE;
		}
	else if ((BASEREF_TX (vt_send_seq) >= BASEREF_TX (vt_max_send_seq)) &&
		(credit == OPC_TRUE))
		{
		credit = OPC_FALSE;
		}
					
	/* Are we in the active phase	*/	
	if (ams_sscop_timer_is_active (AmsC_SSCOP_Timer_POLL))
		{
		/* Set timer No-Response	*/
		ams_sscop_timer_start (AmsC_SSCOP_Timer_NO_RESPONSE);
		}
	/* Are we inthe IDLE phase		*/
	else if (ams_sscop_timer_is_active (AmsC_SSCOP_Timer_IDLE))
		{
		/* No Op */
		}
	/* We are in the transient phase */	
	else
		{
		/* Reset timer Keep-ALive and timer No Reponse	*/
		ams_sscop_timer_stop (AmsC_SSCOP_Timer_KEEP_ALIVE);
		ams_sscop_timer_stop (AmsC_SSCOP_Timer_NO_RESPONSE);

		/* Set timer IDLE			*/
		ams_sscop_timer_start (AmsC_SSCOP_Timer_IDLE);
		}
		
	FOUT;
	} 	
				
static void
ams_sscop_label_K_sub_procs (int incoming_poll_seq)
	{
	int		list_length = 0;
	int		index_i;
	List*	element_list_ptr = OPC_NIL;
	int*	elem_value_ptr;
	Packet*	sd_pdu_pkptr = OPC_NIL;
	AmsT_SSCOP_STAT_Pdu_Params* stat_pdu_params_ptr = OPC_NIL;

	/** Label 'K' on sheet 42 of figure 20  	**/
	FIN (ams_sscop_label_K_sub_procs ());

	/* Store the expected in-sequence PDU number into a local variable.	*/
	index_i = vr_receive_seq;

	/* Create the list that will carry the acked sequence numbers */
	element_list_ptr = op_prg_list_create ();
	
	/* Also prepare the STAT PDU parameters		*/
	stat_pdu_params_ptr = (AmsT_SSCOP_STAT_Pdu_Params *)
				ams_sscop_sup_pdu_params_create (AmsC_SSCOP_Pdu_Type_STAT);
	stat_pdu_params_ptr->N_PS = incoming_poll_seq;
	stat_pdu_params_ptr->N_MR = vr_max_receive_seq;
	stat_pdu_params_ptr->N_R  = vr_receive_seq;
	stat_pdu_params_ptr->elem_list_ptr = element_list_ptr;

	if (index_i == vr_highest_seq)
		{
		/* Send out a stat PDU and exit			*/
		ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_STAT, stat_pdu_params_ptr);
		FOUT;
		}
	else 
		{
		while (BASEREF_RX (index_i) < BASEREF_RX (vr_highest_seq))
			{
			/* Attempt to locate a SD PDU whose N(S) */
			/* == index_i in the receive buffer		 */
			if (ams_sscop_queue_lookup (receive_buf, index_i, &sd_pdu_pkptr, 
					AMSC_SSCOP_ACTION_LEAVE_IN_QUEUE) == OPC_COMPCODE_SUCCESS)	
				{
				INCMOD2P24 (index_i);
				continue;
				}

			/* The SD PDU that we are looking for	*/
			/* is not in the receive buffer			*/
			elem_value_ptr = (int *) op_prg_mem_alloc (sizeof (int));
			*elem_value_ptr = index_i;
			op_prg_list_insert (element_list_ptr, elem_value_ptr, list_length++);
			if (list_length > AMSC_SSCOP_MAX_STAT)
				{
				ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_STAT, stat_pdu_params_ptr);

				/* Start building a new stat list	*/
				/* Create the list that will carry the acked sequence numbers */
				element_list_ptr = op_prg_list_create ();
	
				/* Also prepare the STAT PDU parameters		*/
				stat_pdu_params_ptr = (AmsT_SSCOP_STAT_Pdu_Params *)
							ams_sscop_sup_pdu_params_create (AmsC_SSCOP_Pdu_Type_STAT);
				stat_pdu_params_ptr->N_PS = incoming_poll_seq;
				stat_pdu_params_ptr->N_MR = vr_max_receive_seq;
				stat_pdu_params_ptr->N_R  = vr_receive_seq;
				stat_pdu_params_ptr->elem_list_ptr = element_list_ptr;
				list_length = 0; 
				}

			/* Find the next gap 	*/
			do 
				{ 
				INCMOD2P24 (index_i);
				}
			while ((BASEREF_RX (index_i) < BASEREF_RX (vr_highest_seq)) &&
				  (ams_sscop_queue_lookup (receive_buf, index_i, &sd_pdu_pkptr,
					AMSC_SSCOP_ACTION_LEAVE_IN_QUEUE) == OPC_COMPCODE_FAILURE));

			/* Add the final value of index_i to list	*/
			elem_value_ptr = (int *) op_prg_mem_alloc (sizeof (int));
			*elem_value_ptr = index_i;
			op_prg_list_insert (element_list_ptr, elem_value_ptr, list_length++);

			if ( index_i == vr_highest_seq)
				break;
			else	
				continue;
			}

		}
	/* Send out a stat PDU					*/
	ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_STAT, stat_pdu_params_ptr);
		
	FOUT;
	}

/** Procedures for Transmission control - retransmission	**/
/* checks, in-sequence checks etc.							**/
Boolean
ams_sscop_retrans_check (int in_seq)
	{
	/** Checks if the PDU that was received was the one that**/
	/** was expected										**/
	FIN (ams_sscop_retrans_check (int in_seq))

	if (vr_conn_seq == in_seq)
		{
		FRET (OPC_TRUE);
		}
	else
		vr_conn_seq = in_seq;

	FRET (OPC_FALSE);	
	}

/** PDU support	procedures	**/
List*
ams_sscop_ustat_list_create (int elem1, int elem2)
	{
	List*			ustat_list_ptr = OPC_NIL;
	int*			elem1_ptr = OPC_NIL;
	int*			elem2_ptr = OPC_NIL;

	/** Creates a List t be placed in the USTAT 		**/
	FIN (ams_sscop_ustat_list_create (int elem1, int elem2))

	/* Create the list	*/
	ustat_list_ptr = op_prg_list_create ();

	/* List element 1 is VR (H) */
	elem1_ptr = (int *) op_prg_mem_alloc (sizeof (int));
	*elem1_ptr = elem1;
	op_prg_list_insert (ustat_list_ptr, elem1_ptr, OPC_LISTPOS_TAIL);

	/* List element 2 is SD.N(S) */
	elem2_ptr = (int *) op_prg_mem_alloc (sizeof (int));
	*elem2_ptr = elem2;
	op_prg_list_insert (ustat_list_ptr, elem2_ptr, OPC_LISTPOS_TAIL);

	FRET (ustat_list_ptr);
	}

/** There are about 16 PDU types currently identified for 	**/
/** SSCOP. The ATM Model Suite uses a single PDU format 	**/
/** and sets the appropriate PDU parameters based on the	**/
/** PDU Type code.											**/
 
static void
ams_sscop_pdu_send (AmsT_SSCOP_Pdu_Type pdu_type, void* pdu_params_ptr)
	{
	AmsT_SSCOP_BGN_Pdu_Params*		bgn_pdu_params_ptr 	= OPC_NIL;
	AmsT_SSCOP_POLL_Pdu_Params*		poll_pdu_params_ptr = OPC_NIL;
	AmsT_SSCOP_STAT_Pdu_Params*		stat_pdu_params_ptr = OPC_NIL;
	AmsT_SSCOP_USTAT_Pdu_Params*	ustat_pdu_params_ptr= OPC_NIL;
	AmsT_SSCOP_BGAK_Pdu_Params*		bgak_pdu_params_ptr	= OPC_NIL;
	AmsT_SSCOP_ER_Pdu_Params*		er_pdu_params_ptr	= OPC_NIL;
	AmsT_SSCOP_ERAK_Pdu_Params*		erak_pdu_params_ptr	= OPC_NIL;
	Packet*							pdu_pkptr = OPC_NIL;
	int								pdu_size	= 0;
	int								pdu_params_fd_index  = -1;

	/** Procedure to send a PDU to the lower layer. This	**/
	/** procedure handles only those PDUs that carry only	**/
	/** PDU parameters (Ref 7.5 of Q.2110)					**/
	FIN (ams_sscop_pdu_send (pdu_type))

	/* Create an SSCOP PDU		*/
	pdu_pkptr = op_pk_create_fmt ("ams_sscop_pdu"); 

	/* Assign the pdu type field	*/
	op_pk_nfd_set (pdu_pkptr, "PDU Type", pdu_type);

	/* Get the FD index for the PDU Parameters field		*/
	pdu_params_fd_index = op_pk_nfd_name_to_index (pdu_pkptr, "PDU Parameters");

	switch (pdu_type)
		{
		case AmsC_SSCOP_Pdu_Type_BGN:
			{
			/** The only PDU parameter that the BGN	PDU carries is **/
			/** N(MR) - basis for credit granting by the receiver. **/
			
			/* Create a data element of type BGP PDU parameter and	*/
			/* set the value of N(MR).								*/
			bgn_pdu_params_ptr = (AmsT_SSCOP_BGN_Pdu_Params*) ams_sscop_sup_pdu_params_create (pdu_type);
			bgn_pdu_params_ptr->N_MR  = vr_max_receive_seq;
			bgn_pdu_params_ptr->N_SQ =  vt_conn_seq;
			op_pk_fd_set (pdu_pkptr,  pdu_params_fd_index, OPC_FIELD_TYPE_STRUCT, 
							bgn_pdu_params_ptr, AMSC_SSCOP_BGN_PDU_PARAMS_FD_SIZE*8, 
							op_prg_mem_copy_create, op_prg_mem_free, sizeof (AmsT_SSCOP_BGN_Pdu_Params));

			break;
			}
		case AmsC_SSCOP_Pdu_Type_BGAK:
			{
			/** The only PDU parameter that the BGN	PDU carries is **/
			/** N(MR) - basis for credit granting by the receiver. **/
			
			/* Create a data element of type BGP PDU parameter and	*/
			/* set the value of N(MR).								*/
			bgak_pdu_params_ptr = (AmsT_SSCOP_BGAK_Pdu_Params*) ams_sscop_sup_pdu_params_create (pdu_type);
			bgak_pdu_params_ptr->N_MR  = vr_max_receive_seq;

			/* Set the PDU Parameters field. fd_set is used to set	*/
			/* the correct size of the field.						*/
			op_pk_fd_set (pdu_pkptr, pdu_params_fd_index, OPC_FIELD_TYPE_STRUCT, 
							bgak_pdu_params_ptr, AMSC_SSCOP_BGAK_PDU_PARAMS_FD_SIZE*8, 
							op_prg_mem_copy_create, op_prg_mem_free, sizeof (AmsT_SSCOP_BGAK_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_SD:
			{
			/* Use ams_sscop_pdu_to_lower_layer_send */
			/* send SD PDUs directly to the lower 	 */
			/* layers.								 */
			break;
			}
		case AmsC_SSCOP_Pdu_Type_USTAT:
			{
			/* Ustat PDU pass in a valid pdu params struct as argument	*/
			ustat_pdu_params_ptr = (AmsT_SSCOP_USTAT_Pdu_Params*) pdu_params_ptr;
			op_pk_fd_set (pdu_pkptr, pdu_params_fd_index, OPC_FIELD_TYPE_STRUCT, 
							ustat_pdu_params_ptr, AMSC_SSCOP_USTAT_PDU_PARAMS_FD_SIZE*8, 
							ams_sscop_sup_pdu_params_copy, ams_sscop_sup_pdu_params_destroy, sizeof (AmsT_SSCOP_USTAT_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_POLL:
			{
			poll_pdu_params_ptr = (AmsT_SSCOP_POLL_Pdu_Params*) ams_sscop_sup_pdu_params_create (pdu_type);
			poll_pdu_params_ptr->N_PS = vt_poll_seq;
			poll_pdu_params_ptr->N_S  = vt_send_seq;
			op_pk_fd_set (pdu_pkptr, pdu_params_fd_index, OPC_FIELD_TYPE_STRUCT, 
							poll_pdu_params_ptr, AMSC_SSCOP_POLL_PDU_PARAMS_FD_SIZE*8, 
							op_prg_mem_copy_create, op_prg_mem_free, sizeof (AmsT_SSCOP_POLL_Pdu_Params));
			break;
			}	
		case AmsC_SSCOP_Pdu_Type_STAT:
			{
			stat_pdu_params_ptr = (AmsT_SSCOP_STAT_Pdu_Params*) pdu_params_ptr;
			pdu_size = ams_sscop_stat_pdu_params_fd_size_compute (stat_pdu_params_ptr);
			op_pk_fd_set (pdu_pkptr, pdu_params_fd_index, OPC_FIELD_TYPE_STRUCT, 
							stat_pdu_params_ptr, pdu_size*8, ams_sscop_sup_pdu_params_copy, 
							ams_sscop_sup_pdu_params_destroy, sizeof (AmsT_SSCOP_STAT_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_ER:
			{
			er_pdu_params_ptr = (AmsT_SSCOP_ER_Pdu_Params*) ams_sscop_sup_pdu_params_create (pdu_type);
			er_pdu_params_ptr->N_MR	= vr_max_receive_seq;
			er_pdu_params_ptr->N_SQ = vt_conn_seq;
			op_pk_fd_set (pdu_pkptr, pdu_params_fd_index, OPC_FIELD_TYPE_STRUCT, 
							er_pdu_params_ptr, AMSC_SSCOP_ER_PDU_PARAMS_FD_SIZE*8, 
							op_prg_mem_copy_create, op_prg_mem_free, sizeof (AmsT_SSCOP_ER_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_ERAK:
			{
			erak_pdu_params_ptr = (AmsT_SSCOP_ERAK_Pdu_Params*) ams_sscop_sup_pdu_params_create (pdu_type);
			erak_pdu_params_ptr->N_MR	= vr_max_receive_seq;
			op_pk_fd_set (pdu_pkptr, pdu_params_fd_index, OPC_FIELD_TYPE_STRUCT, 
							erak_pdu_params_ptr, AMSC_SSCOP_ERAK_PDU_PARAMS_FD_SIZE*8, 
							op_prg_mem_copy_create, op_prg_mem_free, sizeof (AmsT_SSCOP_ERAK_Pdu_Params));
			break;
			}
		case AmsC_SSCOP_Pdu_Type_END:
		case AmsC_SSCOP_Pdu_Type_ENDAK:
		case AmsC_SSCOP_Pdu_Type_BGREJ:
			{
			 /* No special PDU parameters are carried by these PDUs	*/
			 break;
			}			
		default:
			{
			/* Signal an error indicating unknown PDU type			*/
			ams_sscop_fatal_error ("In ams_sscop_pdu_send", "Unknown PDU Type");
			}
		}

	/* Send the PDU out to the lower layer			*/
	ams_sscop_pdu_to_lower_layer_send (pdu_pkptr);
	
	FOUT;
	}

static int
ams_sscop_stat_pdu_params_fd_size_compute (AmsT_SSCOP_STAT_Pdu_Params* stat_pdu_params_ptr)
	{
	int 		num_elems 	= 0;
	int			pdu_size	= 0;

	/** Computes the size of the PDU Parameters field based on	**/
	/** number of parameters carried in this PDU.				**/
	FIN (ams_sscop_stat_pdu_params_fd_size_compute (AmsT_SSCOP_STAT_Pdu_Params* stat_pdu_params_ptr))

	/* Contents: a list of stat elements (3+1 octs each)*/
	/* N(PS) - Poll Sequence (3 octets). N(MR) (3 octs)	*/
	/* N(R) highest in-seq SDU received (3 octets) and 	*/
	/* 2 octets reserved.								*/
	num_elems = op_prg_list_size (stat_pdu_params_ptr->elem_list_ptr);
	pdu_size = 	4*num_elems + AMSC_SSCOP_PDU_PARAM_NMR_SIZE + AMSC_SSCOP_PDU_PARAM_NPS_SIZE +
				AMSC_SSCOP_PDU_PARAM_NR_SIZE + 2;

	FRET (pdu_size);
	}

/** Procedures involved with sending data to SSCOP peers **/
static void
ams_sscop_data_send ()
	{
	int 	retrans_queue_size = 0;
	Packet* sd_pdu_pkptr = OPC_NIL;
	Packet* copy_sd_pdu_pkptr = OPC_NIL;
	Packet* msg_unit_pkptr	  = OPC_NIL;
	int 	trans_queue_size  = 0;
	AmsT_SSCOP_SD_Pdu_Params*	sd_pdu_params_ptr = OPC_NIL;

	/** This procedure corresponds to the actions 	**/
	/** described in sheet 38 of figure 20 of the 	**/
	/** recommendation. The actions are is response	**/
	/** to receiving a SD Queued up signal.			**/
	FIN (ams_sscop_data_send ());

	/* Do while the retransmission buffer is not 	*/
	/* or vt_send in leser than vt_max_send or the	*/
	/* timer_IDLE is active.						*/
	retrans_queue_size = op_prg_list_size (retrans_queue);
	while 	((retrans_queue_size > 0) 				||
			 (BASEREF_TX (vt_send_seq) < BASEREF_TX (vt_max_send_seq))	||
			 (ams_sscop_timer_is_active (AmsC_SSCOP_Timer_IDLE)))
			{
			/* Service the retransmission queue first 	*/
			/* if it is not empty						*/
			if (retrans_queue_size > 0)
				{
				/* Remove the SD PDU for retransmission	*/
				sd_pdu_pkptr = (Packet *) op_prg_list_remove (retrans_queue, 
												   OPC_LISTPOS_HEAD);
				retrans_queue_size--;

				/* Make a copy of the packet			*/
				copy_sd_pdu_pkptr = op_pk_copy (sd_pdu_pkptr);
	
				/* Transmit the SD PDU					*/
				ams_sscop_pdu_to_lower_layer_send (copy_sd_pdu_pkptr);

				/* Check to see if the POLL after 		*/
				/* retransmission feature is enabled.	*/
				if ((poll_after_retrans == OPC_FALSE)	||
					(poll_after_retrans == OPC_TRUE &&
					 retrans_queue_size > 0))
					{
					/* Execure procedures under label 'B'	*/
					ams_sscop_label_B_sub_procs ();	
					}
				else
					{
					/* Fall through to label 'A'			*/
					ams_sscop_label_A_sub_procs ();
					}
				}
			else
				{
				/* The retrans queue is empty. Check the	*/
				/* transmission queue.						*/
				trans_queue_size = op_prg_list_size (trans_queue);

				if (trans_queue_size > 0)
					{
					/* Check if the available credit allows	*/
					/* for transmission.					*/
					if (BASEREF_TX (vt_send_seq) < BASEREF_TX (vt_max_send_seq))
						{
						/* Data can be sent to the peer		*/
						/* remove the Message Unit from the	*/
						/* transmission queue				*/
						msg_unit_pkptr = (Packet *) 
								op_prg_list_remove (trans_queue, OPC_LISTPOS_HEAD);

						/* Create a SD PDU for transmission	*/
						sd_pdu_params_ptr = (AmsT_SSCOP_SD_Pdu_Params*) \
										   ams_sscop_sup_pdu_params_create (AmsC_SSCOP_Pdu_Type_SD);

						/* Store value of the vt_poll_send	*/
						sd_pdu_params_ptr->N_PS = vt_poll_seq;
						sd_pdu_params_ptr->N_S =  vt_send_seq;
						sd_pdu_pkptr = ams_sscop_sd_pdu_create (msg_unit_pkptr, sd_pdu_params_ptr);

						/* Make a copy of the sd_pdu_pkptr	*/
						copy_sd_pdu_pkptr = op_pk_copy (sd_pdu_pkptr);

						/* Send the original SD PDU to lower layer */
						ams_sscop_pdu_to_lower_layer_send (sd_pdu_pkptr);

						/* save the SD PDU in the transmit	*/
						/* buffer							*/
						ams_sscop_queue_insert (trans_buf, copy_sd_pdu_pkptr);	

						/* Increment the send sequence num	*/
						INCMOD2P24 (vt_send_seq);

						/* Execute sub procs under label 'B'*/
						ams_sscop_label_B_sub_procs ();
						}
					else
						{
						/* Available credit does not permit	*/
						/* transmission of data				*/
						ams_sscop_timer_stop  (AmsC_SSCOP_Timer_IDLE);
						ams_sscop_timer_start (AmsC_SSCOP_Timer_NO_RESPONSE);
				
						/* Call sub procs under label 'A'	*/
						ams_sscop_label_A_sub_procs ();
						}
					}
				else
					{
					/* The transmission queue is also empty */
					/* break out of the loop				*/
					break;
					}
				}
			}
	FOUT;
	}

/** Communications mechanisims. Exchange of signals and **/
/** message units between higher (CC) and lower (ATM)	**/
/** layers.												**/
static void
ams_sscop_pdu_to_lower_layer_send (Packet* pdu_pkptr)
	{
	/** Procedure to send information to the lower 	**/
	/** layer - which is AAL-CPCS. 					**/
	FIN (ams_sscop_pdu_to_lower_layer_send ())

	/* Set the required info in parent child memory */
	to_aal_conn_ev_info_ptr->intrpt_data = pdu_pkptr;
	
	if (op_pro_valid (*aal_conn_prohandle_ptr))
		op_pro_invoke (*aal_conn_prohandle_ptr, to_aal_conn_ev_info_ptr);

	/* Reinitialize the entries of parent child mem	*/
	/* Just making sure that there is no stale info	*/
	ams_sscop_ptc_mem_initialize (to_aal_conn_ev_info_ptr);
			
	FOUT;
	}

static void
ams_sscop_signal_to_higher_layer_send (int signal_code, Packet* data_pkptr)
	{
	Ici*	intf_iciptr 	= OPC_NIL;
	double	current_time;

	/** Procedure to signal the higher layer with	**/
	/** Response and Indication signals.			**/
	FIN (ams_sscop_signal_to_higher_layer_send (int signal_code, Packet* data_pkptr));
	
	/* Store the current simulation time into a		*/
	/* local variable.								*/
	current_time = op_sim_time ();
	
	/* Create a connection ICI				*/
	intf_iciptr = op_ici_create (AMSC_CONN_ICI);

	/* Set the connection handle and the 	*/
	/* the signal and send it with the data	*/
	if (intf_iciptr == OPC_NIL 								||
		op_ici_attr_set (intf_iciptr, "atm conn handle",
			atm_connection_handle) == OPC_COMPCODE_FAILURE 	||  
		op_ici_attr_set (intf_iciptr, "primitive",
			signal_code) == OPC_COMPCODE_FAILURE) 

		{
		ams_sscop_fatal_error ("In signal_to_higher_layer procedure", 
								"Unable to initialize interface ICI");
		}

	/* Install the ICI for deliver with the interrupt	*/
	op_ici_install (intf_iciptr);
	switch (signal_code)
		{
		/* Data indication needs to be accompanied	*/
		/* by the actual data.						*/
		case AMSC_AA_DATA_Ind:
			
			/* Send the packet out					*/
			op_pk_send (data_pkptr, to_higher_layer_strm_index);	 
			break;

		default:
			/* None of the other signals carry data along		*/
			op_intrpt_schedule_remote (current_time, AMSC_SSCOP_INTRPT_CODE_NULL,
										higher_layer_module_id);
			break;									
		}	

	FOUT;
	}

/** PDU Creation procedures	**/
static Packet*
ams_sscop_sd_pdu_create (Packet* msg_unit_pkptr, AmsT_SSCOP_SD_Pdu_Params* sd_pdu_params_ptr)
	{
	Packet* pdu_pkptr = OPC_NIL;

	/** Creates and returns an SD PDU	**/
	FIN (ams_sscop_sd_pdu_create (msg_unit_pkptr))

	pdu_pkptr = op_pk_create_fmt ("ams_sscop_pdu");
	op_pk_nfd_set (pdu_pkptr, "PDU Type", AmsC_SSCOP_Pdu_Type_SD);
	op_pk_nfd_set (pdu_pkptr, "PDU Parameters", sd_pdu_params_ptr, op_prg_mem_copy_create,
							 op_prg_mem_free, sizeof (AmsT_SSCOP_SD_Pdu_Params));
	op_pk_nfd_set (pdu_pkptr, "Information", msg_unit_pkptr);

	FRET (pdu_pkptr);
	}

/** Timer Management procedures	**/
static void
ams_sscop_timer_start (AmsT_SSCOP_Timer timer_type)
	{
	double cur_time;

	/** Starts the specified timer	**/
	FIN (ams_sscop_timer_start (timer_type));
	
	cur_time = op_sim_time ();

	switch (timer_type)
		{
		case AmsC_SSCOP_Timer_POLL:
			{
			if ((op_ev_valid (timer_poll_evh) == OPC_TRUE) &&
				(op_intrpt_code () !=AmsC_SSCOP_Timer_POLL)) 
				{
				op_ev_cancel (timer_poll_evh);
				}

			timer_poll_evh = op_intrpt_schedule_self ((cur_time + timer_poll_value),
														AmsC_SSCOP_Timer_POLL);
			break;
			}

		case AmsC_SSCOP_Timer_NO_RESPONSE:
			{
			if ((op_ev_valid (timer_noresp_evh) == OPC_TRUE) &&
				(op_intrpt_code () !=AmsC_SSCOP_Timer_NO_RESPONSE)) 
				{
				op_ev_cancel (timer_noresp_evh);
				}

			timer_noresp_evh = op_intrpt_schedule_self ((cur_time + timer_noresp_value),
														AmsC_SSCOP_Timer_NO_RESPONSE);
			break;
			}

		case AmsC_SSCOP_Timer_KEEP_ALIVE:
			{
			if ((op_ev_valid (timer_keepalive_evh) == OPC_TRUE) &&
				(op_intrpt_code () !=AmsC_SSCOP_Timer_KEEP_ALIVE)) 
				{
				op_ev_cancel (timer_keepalive_evh);
				}

			timer_keepalive_evh = op_intrpt_schedule_self ((cur_time + timer_keepalive_value),
														AmsC_SSCOP_Timer_KEEP_ALIVE);
			break;
			} 
		
		case AmsC_SSCOP_Timer_IDLE:
			{
			if (sscop_sim_eff_mode_enabled == OPC_TRUE)
				{
				/* In this mode the timer IDLE is never started, which 	*/
				/* amounts to a timer IDLE value of infinity  This way 	*/
				/* there will be POLL PDU sent for IDLE timer expiry	*/
				timer_idle_active = OPC_TRUE;
				}
			else
				{
				if ((op_ev_valid (timer_idle_evh) == OPC_TRUE) &&
					(op_intrpt_code () !=AmsC_SSCOP_Timer_IDLE)) 
					{
					op_ev_cancel (timer_idle_evh);
					}

				/* Schedule the timeout									*/
				timer_idle_evh = op_intrpt_schedule_self ((cur_time + timer_idle_value),
														AmsC_SSCOP_Timer_IDLE);
				}

			break;
			}

		case AmsC_SSCOP_Timer_CC:
			{
			if ((op_ev_valid (timer_cc_evh) == OPC_TRUE) &&
				(op_intrpt_code () !=AmsC_SSCOP_Timer_CC)) 
				{
				op_ev_cancel (timer_cc_evh);
				}

			timer_cc_evh = op_intrpt_schedule_self ((cur_time + timer_cc_value),
													AmsC_SSCOP_Timer_CC);
			break;
			}

		default:
			{
			/* Unrecognized timer type	*/
			ams_sscop_fatal_error ("In function timer_start",
									"Unrecognized timer type");
			}

		/* End of switch */
		}

	FOUT;
	}

static void
ams_sscop_timer_stop  (AmsT_SSCOP_Timer timer_type)
	{
	/* Stops timers	- if active	*/
	FIN(ams_sscop_timer_stop (AmsT_SSCOP_Timer timer_type))

	switch (timer_type)
		{
		case AmsC_SSCOP_Timer_POLL:
			{
			if (op_ev_valid (timer_poll_evh) &&
				op_ev_pending (timer_poll_evh))
				{
				op_ev_cancel (timer_poll_evh);
				}
			break;
			}
		case AmsC_SSCOP_Timer_NO_RESPONSE:
			{
			if (op_ev_valid (timer_noresp_evh) &&
				op_ev_pending (timer_noresp_evh))
				{
				op_ev_cancel (timer_noresp_evh);
				}
			break;
			}
		case AmsC_SSCOP_Timer_KEEP_ALIVE:
			{
			if (op_ev_valid (timer_keepalive_evh) &&
				op_ev_pending (timer_keepalive_evh))
				{
				op_ev_cancel (timer_keepalive_evh);
				}
			break;
			} 
		case AmsC_SSCOP_Timer_IDLE:
			{
			if (sscop_sim_eff_mode_enabled == OPC_TRUE)
				{
				/* In this mode the timer IDLE is never started, which 	*/
				/* amounts to a timer IDLE value of infinity  This way 	*/
				/* there will be POLL PDU sent for IDLE timer expiry	*/
				timer_idle_active = OPC_FALSE;
				}
			else
				{
				/* Cancel the timer if it is active						*/
				if (op_ev_valid (timer_idle_evh) &&
					op_ev_pending (timer_idle_evh))
					{
					op_ev_cancel (timer_idle_evh);
					}
				}
			
			break;
			}
		case AmsC_SSCOP_Timer_CC:
			{
			if (op_ev_valid (timer_cc_evh) &&
				op_ev_pending (timer_cc_evh))
				{
				op_ev_cancel (timer_cc_evh);
				}
			break;
			}
		default:
			{
			/* Unrecognized timer type	*/
			ams_sscop_fatal_error ("In function timer_stop",
									"Unrecognized timer type");
			}
		/* End of switch */
		}

	FOUT;
	}

static void
ams_sscop_data_xfer_timers_stop (void)
	{
	/** Stop timers POLL, KeepAlive, NoResp and Idle **/
	FIN (ams_sscop_data_xfer_timers_stop (void))

	ams_sscop_timer_stop (AmsC_SSCOP_Timer_POLL);
	ams_sscop_timer_stop (AmsC_SSCOP_Timer_KEEP_ALIVE);
	ams_sscop_timer_stop (AmsC_SSCOP_Timer_NO_RESPONSE);
	ams_sscop_timer_stop (AmsC_SSCOP_Timer_IDLE);

	FOUT;
	}

static Boolean
ams_sscop_timer_is_active (AmsT_SSCOP_Timer timer_type)
	{
	/** Returns TRUE is timer is active.	**/
	FIN (ams_sscop_timer_is_active (AmsT_SSCOP_Timer timer_type))

	switch (timer_type)
		{
		case AmsC_SSCOP_Timer_POLL:
			{
			if (op_ev_valid (timer_poll_evh) == OPC_TRUE)
				{
				FRET (OPC_TRUE);
				}
			break;
			}
		case AmsC_SSCOP_Timer_NO_RESPONSE:
			{
			if (op_ev_valid (timer_noresp_evh) == OPC_TRUE)
				{
				FRET (OPC_TRUE);
				}
			break;
			}
		case AmsC_SSCOP_Timer_KEEP_ALIVE:
			{
			if (op_ev_valid (timer_keepalive_evh) == OPC_TRUE)
				{
				FRET (OPC_TRUE);	
				}
			break;
			} 
		case AmsC_SSCOP_Timer_IDLE:
			{
			if (sscop_sim_eff_mode_enabled == OPC_TRUE)
				{
				/* In this mode the timer IDLE is never started, which 	*/
				/* amounts to a timer IDLE value of infinity  This way 	*/
				/* there will be POLL PDU sent for IDLE timer expiry	*/
				FRET (timer_idle_active);
				}
			else
				{
				/* Return the status of the timer.						*/
				if (op_ev_valid (timer_idle_evh) == OPC_TRUE)
					{
					FRET (OPC_TRUE);
					}
				}
		
			break;
			}

		case AmsC_SSCOP_Timer_CC:
			{
			if (op_ev_valid (timer_cc_evh) == OPC_TRUE)
				{
				FRET (OPC_TRUE);
				}
			break;
			}

		default:
			{
			/* Unrecognized timer type	*/
			ams_sscop_fatal_error ("In function timer_start",
									"Unrecognized timer type");
			FRET (OPC_FALSE);
			}

		/* End of switch */
		}
	/* If nothing has been returned yet, return FALSE	*/
	FRET (OPC_FALSE);
	}

static void
ams_sscop_trace (const char msg_str [80], const char msg_str2 [80])
	{
	FIN (ams_sscop_trace (char msg_str [80], char msg_str2 [80]))

	op_prg_odb_print_minor (msg_str, msg_str2, OPC_NIL);
	FOUT;
	}

static void
ams_sscop_ptc_mem_initialize (AmsT_Aal_Current_Ev_Info* cur_ev_info_ptr)
	{
	/** Initializes all the entries of the parent-child memory	**/
	/** memory, to make sure stale info is not passed around	**/
	FIN (ams_sscop_ptc_mem_initialize (AmsT_Aal_Current_Ev_Info* cur_ev_info_ptr))

	cur_ev_info_ptr->intrpt_code  	= OPC_INT_UNDEF;
	cur_ev_info_ptr->intrpt_type 	= OPC_INT_UNDEF;
	cur_ev_info_ptr->intrpt_ici		= OPC_NIL;
	cur_ev_info_ptr->intrpt_data	= OPC_NIL;

	FOUT;
	}
 
void
ams_sscop_fatal_error (const char msg_str1 [80], const char msg_str2 [80])
	{
	/** The program cannot proceed on encountering a fatal error **/
	/** stop the simualation									 **/
	FIN (ams_sscop_sup_fatal_error (msg_str1, msg_str2))

	op_sim_end (err_msg_str, msg_str1, msg_str2, OPC_NIL);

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
	void ams_aal_sscop (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_aal_sscop_init (int * init_block_ptr);
	void _op_ams_aal_sscop_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_aal_sscop_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_aal_sscop_alloc (VosT_Obtype, int);
	void _op_ams_aal_sscop_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_aal_sscop (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_aal_sscop ());

		{
		/* Temporary Variables */
		/* Stores the current event. This will be used for	*/
		/* transitions between states.						*/
		AmsT_SSCOP_Event			current_event = AmsC_SSCOP_Event_None;
		AmsT_Aal_Current_Ev_Info* 	current_ev_info_ptr = OPC_NIL; 
		
		/* Storage for incoming sequence numbers and acks	*/
		int							incoming_conn_seq;
		
		/* Various PDU parameters	*/
		AmsT_SSCOP_BGN_Pdu_Params*		bgn_pdu_params_ptr 	= OPC_NIL;
		AmsT_SSCOP_BGAK_Pdu_Params*		bgak_pdu_params_ptr	= OPC_NIL;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_aal_sscop")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "Idle", state0_enter_exec, "ams_aal_sscop [Idle enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Idle enter execs]", state0_enter_exec)
				{
				/* Write out a log message indicating that the SSCOP */
				/* process has entered the IDLE state and all data   */
				/* received in this state will be discarded			 */
				if (proc_state != AmsC_SSCOP_State_Idle &&
					current_event == AmsC_SSCOP_Event_Timer_NoResp_Expiry)
					{
					atm_sscop_idle_state_entered_log_write (timer_noresp_value);
					
					/* Cancel all scheduled timers */	
					ams_sscop_data_xfer_timers_stop ();
					
					/* Set connection status to release for signaling channel */
					atm_connection_handle->conn_status = AtmC_Conn_Status_Release;
					
					/* Kill this process and associated connection process */
					op_pro_destroy (*aal_conn_prohandle_ptr);
					
					op_pro_destroy (my_prohandle);
					}
				
				/* Set the state	*/
				proc_state = AmsC_SSCOP_State_Idle;
				
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ams_aal_sscop")


			/** state (Idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "Idle", "ams_aal_sscop [Idle exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Idle exit execs]", state0_exit_exec)
				{
				/* Analyze the current event			*/
				current_event = ams_sscop_ev_analyze (&current_ev_info_ptr);
				
				switch (current_event)
					{
					case AmsC_SSCOP_Event_AA_Estab_Req:
						{
						/* Transition to Outgoing Connection Pending	*/
						break;
						}
				
					case AmsC_SSCOP_Event_BGN:
						{
						/* Transition to incoming connection pending	*/
						break;
						}
				
					case AmsC_SSCOP_Event_BGAK:
						{
						/* This is a wrong state-event combination. 	*/
						/* transition back to IDLE state				*/
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						
						break;
						}
					case AmsC_SSCOP_Event_END:
						{
						/* Send an ENDAK PDU							*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_ENDAK, OPC_NIL);
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						
						break;
				    	}
					case AmsC_SSCOP_Event_ENDAK:
						{
						/* stop the Timer CC if running 				*/
						ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
						
						/* Just destroy the ENDAK PDU				    */
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						
						break;
				    	}
					default:
						{
						/* No other PDUs are expected in this state.	*/
						/* destroy the message and send an END PDU to 	*/
						/* to the other side							*/
						if (current_ev_info_ptr != OPC_NIL)
							{
							op_pk_destroy (current_ev_info_ptr->intrpt_data);
							}
				
						/* Send out an End PDU to the other side		*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
						
						break;
						}
					}	
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (Idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Idle trans conditions]", state0_trans_conds)
			FSM_INIT_COND (BGN)
			FSM_TEST_COND (AA_Estab_Req)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Idle")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "BGN", "", "Idle", "Incoming Conn", "tr_1", "ams_aal_sscop [Idle -> Incoming Conn : BGN / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "AA_Estab_Req", "", "Idle", "Outgoing Conn", "tr_9", "ams_aal_sscop [Idle -> Outgoing Conn : AA_Estab_Req / ]")
				FSM_CASE_TRANSIT (2, 0, state0_enter_exec, ;, "default", "", "Idle", "Idle", "tr_182", "ams_aal_sscop [Idle -> Idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Outgoing Conn) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Outgoing Conn", state1_enter_exec, "ams_aal_sscop [Outgoing Conn enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Outgoing Conn enter execs]", state1_enter_exec)
				{
				/* Set the state	*/
				proc_state = AmsC_SSCOP_State_Outgoing_Conn_Pending;
				
				/* clear all buffers	*/
				ams_sscop_queue_reset (trans_buf);
				ams_sscop_queue_reset (trans_queue);
				ams_sscop_queue_reset (retrans_queue);
				ams_sscop_queue_reset (receive_buf);
				
				/* Initialize the transmitters state variables	*/
				vt_cc		 = 1;
				vt_conn_seq += 1;
				
				/* Trace info						*/
				if (SSCOP_TRACE_ALL || SSCOP_TRACE_CONN)
					{
					ams_sscop_trace ("Received AA Establish Request", "Sending BGN message");
					}
				
				/* Send out a BGN PDU				*/
				ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGN, OPC_NIL);
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_aal_sscop")


			/** state (Outgoing Conn) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Outgoing Conn", "ams_aal_sscop [Outgoing Conn exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Outgoing Conn exit execs]", state1_exit_exec)
				{
				/* Analyze the current event			*/
				current_event = ams_sscop_ev_analyze (&current_ev_info_ptr);
				
				switch (current_event)
					{
					case AmsC_SSCOP_Event_BGAK:
						{
						/* Reset the timer_cc		*/
						ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
				
						/* Retrieve and store the peer's credit information	*/
						op_pk_nfd_get (current_ev_info_ptr->intrpt_data, "PDU Parameters", &bgak_pdu_params_ptr);
						vt_max_send_seq 	= bgak_pdu_params_ptr->N_MR;
				
						/* Send a Establish confirm message to the application	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_ESTAB_Con, OPC_NIL);
				
						/* Free up the memory for the PDU and PDU params	*/
						op_prg_mem_free (bgak_pdu_params_ptr);
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
				
						/* Start the data transfer timers.					*/
						ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);
						ams_sscop_timer_start (AmsC_SSCOP_Timer_NO_RESPONSE);
						
						break;
						}
					case AmsC_SSCOP_Event_BGN:
						{
						/* sheet 10 of figure 20/ Q.2110	*/
						op_pk_nfd_get (current_ev_info_ptr->intrpt_data, "PDU Parameters", &bgn_pdu_params_ptr);
						vt_max_send_seq 	= bgn_pdu_params_ptr->N_MR;
						incoming_conn_seq	= bgn_pdu_params_ptr->N_SQ;
				
						/* Check for retransmission	*/
						if (ams_sscop_retrans_check (incoming_conn_seq) == OPC_TRUE)
							{
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGREJ, OPC_NIL);
							}
						else
							{
							/* Reset the timer_cc				*/
							ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
				
							/* Send BGAK PDU	*/
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGAK, OPC_NIL);
				
							/* Initialize the queues							*/
							trans_queue 	= op_prg_list_create ();
							trans_buf		= op_prg_list_create ();
							retrans_queue 	= op_prg_list_create ();
							receive_buf 	= op_prg_list_create ();
							
							/* Start the data transfer timers.					*/
							ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);
							ams_sscop_timer_start (AmsC_SSCOP_Timer_NO_RESPONSE);
						
						
							/* Send an Establish Indication to higher layer	*/
							ams_sscop_signal_to_higher_layer_send (AMSC_AA_ESTAB_Con, OPC_NIL);
				
							/* Free up the memory for the PDU and PDU params	*/
							op_pk_destroy (current_ev_info_ptr->intrpt_data);
							}
				
						/* Free the memory for PDU parameters.				*/
						op_prg_mem_free (bgn_pdu_params_ptr);
						
						break;
						}
					case AmsC_SSCOP_Event_Timer_CC_Expiry:
						{
						/* Check if the number of unacked CC PDUs has 		*/
						/* exceeded the max unacked CCs						*/
						if (vt_cc > vt_max_cc)
							{
							/* Send an END PDU to the peer and transition	*/
							/* to the IDLE state							*/
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
				
							/* Send a Release Indication to the application	*/
							ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Ind, OPC_NIL);
							}
						else
							{
							/* Increment the number of unacked CC PDUs and	*/
							/* retransmit the BGN PDU						*/
							vt_cc++;
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGN, OPC_NIL);
				
							/* Restart the timer CC							*/
							ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
							}
						break;
						}
					case AmsC_SSCOP_Event_END:
						{
						/* Send an ENDAK PDU							*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_ENDAK, OPC_NIL);
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						break;
						}
					default:
						{
						/* No other PDUs are expected in this state.	*/
						/* destroy the message and send an END PDU to 	*/
						/* to the other side							*/
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						
						/* There is no need to take any other action, 		*/
						/* such as sending and END PDU to the other side. 	*/
						}
					}	
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (Outgoing Conn) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Outgoing Conn trans conditions]", state1_trans_conds)
			FSM_INIT_COND (AA_Release_Ind)
			FSM_TEST_COND (AA_Estab_Con || BGN || BGAK)
			FSM_TEST_COND (AA_Release_Req)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Outgoing Conn")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "AA_Release_Ind", "", "Outgoing Conn", "Idle", "tr_8", "ams_aal_sscop [Outgoing Conn -> Idle : AA_Release_Ind / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "AA_Estab_Con || BGN || BGAK", "", "Outgoing Conn", "Data Xfer", "tr_15", "ams_aal_sscop [Outgoing Conn -> Data Xfer : AA_Estab_Con || BGN || BGAK / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "AA_Release_Req", "", "Outgoing Conn", "Outgoing disconn", "tr_17", "ams_aal_sscop [Outgoing Conn -> Outgoing disconn : AA_Release_Req / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, ;, "default", "", "Outgoing Conn", "Outgoing Conn", "tr_193", "ams_aal_sscop [Outgoing Conn -> Outgoing Conn : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Incoming Conn) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "Incoming Conn", state2_enter_exec, "ams_aal_sscop [Incoming Conn enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Incoming Conn enter execs]", state2_enter_exec)
				{
				/* Set the state	*/
				proc_state = AmsC_SSCOP_State_Incoming_Conn_Pending;
				
				/* Retrieve receive buffer information from */
				/* the BGN message							*/
				op_pk_nfd_access (current_ev_info_ptr->intrpt_data, "PDU Parameters", &bgn_pdu_params_ptr);
				vt_max_send_seq 	= bgn_pdu_params_ptr->N_MR;
				incoming_conn_seq	= bgn_pdu_params_ptr->N_SQ;
				
				/* Check for retransmission	*/
				if (ams_sscop_retrans_check (incoming_conn_seq) == OPC_TRUE)
					{
					/* Trace info						*/
					if (SSCOP_TRACE_ALL || SSCOP_TRACE_CONN)
						{
						ams_sscop_trace ("Detected BGN Message Retransmission", 
										 "Sending BGREJ to peer");
						}
					ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGREJ, OPC_NIL);
					}
				else
					{
					/* Trace info						*/
					if (SSCOP_TRACE_ALL || SSCOP_TRACE_CONN)
						{
						ams_sscop_trace ("Received BGN Message", "Sending Establish Response to Application");
						}
				
					/* Send an Establish Indication to higher layer	*/
					ams_sscop_signal_to_higher_layer_send (AMSC_AA_ESTAB_Ind, OPC_NIL);
					
					/* The current assumption is that the application		*/
					/* accepts all incoming connection requests. So set		*/
					/* the current event as AmsC_SSCOP_Event_AA_Estab_Res	*/
					/* and transition to the data xfer state after going 	*/
					/* through the exit execs of the Incoming Conn Pending	*/	
					current_event = AmsC_SSCOP_Event_AA_Estab_Res;
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (Incoming Conn) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "Incoming Conn", "ams_aal_sscop [Incoming Conn exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Incoming Conn exit execs]", state2_exit_exec)
				{
				
				switch (current_event)
					{
					case AmsC_SSCOP_Event_AA_Estab_Res:
						{
						/* Ref: Shet 11 of Figure 20 / q.2110	*/
						
						/* Clear all buffers					*/
						ams_sscop_queue_reset (trans_buf);
						ams_sscop_queue_reset (trans_queue);
						ams_sscop_queue_reset (retrans_queue);
						ams_sscop_queue_reset (receive_buf);
					
						/* Send out a BGAK PDU. The procedure	*/
						/* will fill the BGAK PDU Parameters	*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGAK, OPC_NIL);
				
						/* Set the data transfer timers			*/
						ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);
						ams_sscop_timer_start (AmsC_SSCOP_Timer_NO_RESPONSE);
					
						/* Transition to Data xfer ready		*/	
						break;
						}
				
					case AmsC_SSCOP_Event_AA_Release_Req:
						{
						/* Sheet 11 of figure 20 / q.2110		*/
						
						/* Send out a BGREJ PDU					*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGREJ, OPC_NIL);
				
						/* Transition to IDLE state				*/
						break;
						}
					
					case AmsC_SSCOP_Event_BGN:
						{
						/* sheet 11 of figure 20 / Q.2110		 	*/
						op_pk_nfd_access (current_ev_info_ptr->intrpt_data, "PDU Parameters", &bgn_pdu_params_ptr);
						incoming_conn_seq	= bgn_pdu_params_ptr->N_SQ;
				
						/* Check for retransmission	*/
						if (ams_sscop_retrans_check (incoming_conn_seq) == OPC_TRUE)
							{
							/* This should not happen. Ignore message*/
							}
						else
							{
							/* Get the new Max Receive Variable of 	*/
							/* the receiver							*/
							vt_max_send_seq 	= bgn_pdu_params_ptr->N_MR;
						
							/* We will not send another AA_Estab_Ind*/
							/* to the application. Move to data  	*/
							/* transfer state						*/
							}
				
						break;
						}
				
					case AmsC_SSCOP_Event_ER:
					case AmsC_SSCOP_Event_BGAK:
						{
						/* No special indications will be sent		*/
						/* Return back to this state				*/
						break;
						}
				
					case AmsC_SSCOP_Event_ENDAK:
					case AmsC_SSCOP_Event_BGREJ:
						{
						/* Release Indication to the Application	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Ind, OPC_NIL);
						break;
						}
				
					case AmsC_SSCOP_Event_SD:
					case AmsC_SSCOP_Event_USTAT:
					case AmsC_SSCOP_Event_STAT:
					case AmsC_SSCOP_Event_POLL:
						{
						/* Send out an END PDU						*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
				
						/* Release Indication to the application	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Ind, OPC_NIL);
				
						/* Set the current event to Release Ind		*/
						current_event = AmsC_SSCOP_Event_AA_Release_Ind;
						break;
						}
				
					case AmsC_SSCOP_Event_END:
						{
						/* Send out an ENDAK PDU					*/	
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
				
						/*Release Indication to the higher layer	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Ind, OPC_NIL);
						break;
						}
				
					default:
						break;
					
					/* End of switch								*/
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (Incoming Conn) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Incoming Conn trans conditions]", state2_trans_conds)
			FSM_INIT_COND (AA_Release_Ind || BGREJ || END)
			FSM_TEST_COND (AA_Release_Req)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Incoming Conn")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "AA_Release_Ind || BGREJ || END", "", "Incoming Conn", "Idle", "tr_3", "ams_aal_sscop [Incoming Conn -> Idle : AA_Release_Ind || BGREJ || END / ]")
				FSM_CASE_TRANSIT (1, 0, state0_enter_exec, ;, "AA_Release_Req", "", "Incoming Conn", "Idle", "tr_4", "ams_aal_sscop [Incoming Conn -> Idle : AA_Release_Req / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "default", "", "Incoming Conn", "Data Xfer", "tr_48", "ams_aal_sscop [Incoming Conn -> Data Xfer : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Outgoing disconn) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "Outgoing disconn", state3_enter_exec, "ams_aal_sscop [Outgoing disconn enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Outgoing disconn enter execs]", state3_enter_exec)
				{
				/* Set the state	*/
				proc_state = AmsC_SSCOP_State_Outgoing_Disconn_Pending;
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"ams_aal_sscop")


			/** state (Outgoing disconn) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Outgoing disconn", "ams_aal_sscop [Outgoing disconn exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Outgoing disconn exit execs]", state3_exit_exec)
				{
				/* Analyze the current event			*/
				current_event = ams_sscop_ev_analyze (&current_ev_info_ptr);
				
				switch (current_event)
					{
					/* Higher layer signals								*/
				
					case AmsC_SSCOP_Event_AA_Estab_Req:
						{
						/* Reset Timer CC		*/
						ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
						
						/* clear all buffers	*/
						ams_sscop_queue_reset (trans_buf);
						ams_sscop_queue_reset (trans_queue);
						ams_sscop_queue_reset (retrans_queue);
						ams_sscop_queue_reset (receive_buf);
				
						/* Initialize connection control seq numbers	*/
						vt_cc  		= 1;
						vt_conn_seq += 1;
				
						/* Send out a BGN PDU							*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGN, OPC_NIL);
				
						/* Start the TIMER CC							*/
						ams_sscop_timer_start (AmsC_SSCOP_Timer_CC);
				
						/* Transition to Outgoing Connection Pending	*/
						break;
						}
				
					/* PDUs from the Peer								*/
					
					case AmsC_SSCOP_Event_SD:
					case AmsC_SSCOP_Event_POLL:
					case AmsC_SSCOP_Event_USTAT:
					case AmsC_SSCOP_Event_STAT:
					case AmsC_SSCOP_Event_ER:
					case AmsC_SSCOP_Event_ERAK:
						{
						/* No Operations.								*/ 
						/* Transition to Outgoing disconnection pending */
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						break;
						}
				
					case AmsC_SSCOP_Event_BGREJ:
					case AmsC_SSCOP_Event_END:
						{
						/* Reset the data transfer timers	*/
						ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
				
						/* Send out an ENDAK PDU 			*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_ENDAK, OPC_NIL);
				
						/* Release Indication to the Application	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Con, OPC_NIL);
				
						/* Transitioning to IDLE state		*/
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						break;
						}
					case AmsC_SSCOP_Event_ENDAK:
						{
						/* No action required.Just transition to IDLE	*/
						ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
						
						/* Release Indication to the Application	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Con, OPC_NIL);
				
						/* Transitioning to IDLE state		*/
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						
						break;
						}
						
					case AmsC_SSCOP_Event_BGN:
						{
						/* Ref: Sheet 16 of Figure 20 / Q.2110			*/
						
						/* Retrieve receive buffer information from */
						/* the BGN message							*/
						op_pk_nfd_access (current_ev_info_ptr->intrpt_data, "PDU Parameters", &bgn_pdu_params_ptr);
						incoming_conn_seq	= bgn_pdu_params_ptr->N_SQ;
					
						/* Check for retransmission	*/
						if (ams_sscop_retrans_check (incoming_conn_seq) == OPC_TRUE)
							{
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGAK, OPC_NIL);
				
							/* Resend the end PDU */
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
				
							/* Set current event to Release_Req	for */
							/* FSM to transition back to this state	*/
							current_event = AmsC_SSCOP_Event_AA_Release_Req;
							}
						else
							{
							/* Reset Timer CC						*/
							ams_sscop_timer_stop (AmsC_SSCOP_Timer_CC);
							vt_max_send_seq 	= bgn_pdu_params_ptr->N_MR;
				
							/* Send an Establish Indication to higher layer	*/
							ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Con, OPC_NIL);
							ams_sscop_signal_to_higher_layer_send (AMSC_AA_ESTAB_Ind, OPC_NIL);
							}
					
						/* Destroy the incoming PDU					*/	
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
				
						break;
						}
				
					/* Timer Expiry		*/
				
					case AmsC_SSCOP_Event_Timer_Poll_Expiry:
					case AmsC_SSCOP_Event_Timer_KeepAlive_Expiry:
						{
						/* Sheet 37 of Figure 20/ Q.2110 */
						INCMOD2P24 (vt_poll_seq);
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_POLL, OPC_NIL);
						vt_poll_data = 0;
						ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);
						break;
						}
				
					case AmsC_SSCOP_Event_Timer_NoResp_Expiry:
						{
						/* Sheet 37 of figure 20 	*/
						/* Reset data transfer timers	*/
						ams_sscop_timer_stop (AmsC_SSCOP_Timer_POLL);
				
						/* Send END PDU				*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
				
						/* transition to IDLE state	*/
						break;
						}
					
					case AmsC_SSCOP_Event_Timer_Idle_Expiry:
						{
						/* sheet 37 of figure 20 	*/
						/* Set Timer No-response	*/
						ams_sscop_timer_start (AmsC_SSCOP_Timer_IDLE);
				
						INCMOD2P24 (vt_poll_seq);
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_POLL, OPC_NIL);
						vt_poll_data = 0;
						ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);
						break;
						}
						
					case AmsC_SSCOP_Event_Timer_CC_Expiry:
						{
						/* sheet 15 of figure 20	*/
						if (vt_cc >= vt_max_cc)
							{
							/* We have reached the retransmission limits	*/
							/* Send a release confirm to the application	*/
							ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Con, OPC_NIL);
				
							/* Set the current event to Release Confirm		*/
							current_event = AmsC_SSCOP_Event_AA_Release_Con;
				
							/* The FSM will transition to the IDLE state	*/
							}
						else
							{
							/* Increment the connection control sequence	*/
							vt_cc += 1;
				
							/* Send another END PDU to the peer				*/
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
					
							/* Set the timer CC								*/	
							ams_sscop_timer_start (AmsC_SSCOP_Timer_CC); 
							
							/* transition back to this state				*/
							}
				
						break;
						}
				
					default:
						{
						ams_sscop_fatal_error ("Unexpected event in Data Xfer State", OPC_NIL);
						break;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (Outgoing disconn) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Outgoing disconn trans conditions]", state3_trans_conds)
			FSM_INIT_COND (AA_Estab_Req)
			FSM_TEST_COND (AA_Release_Con || END || ENDAK || BGREJ)
			FSM_TEST_COND (BGN)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Outgoing disconn")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "AA_Estab_Req", "", "Outgoing disconn", "Outgoing Conn", "tr_36", "ams_aal_sscop [Outgoing disconn -> Outgoing Conn : AA_Estab_Req / ]")
				FSM_CASE_TRANSIT (1, 0, state0_enter_exec, ;, "AA_Release_Con || END || ENDAK || BGREJ", "", "Outgoing disconn", "Idle", "tr_38", "ams_aal_sscop [Outgoing disconn -> Idle : AA_Release_Con || END || ENDAK || BGREJ / ]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "BGN", "", "Outgoing disconn", "Incoming Conn", "tr_76", "ams_aal_sscop [Outgoing disconn -> Incoming Conn : BGN / ]")
				FSM_CASE_TRANSIT (3, 3, state3_enter_exec, ;, "default", "", "Outgoing disconn", "Outgoing disconn", "tr_186", "ams_aal_sscop [Outgoing disconn -> Outgoing disconn : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Recovery) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (4, "Recovery", "ams_aal_sscop [Recovery enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"ams_aal_sscop")


			/** state (Recovery) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "Recovery", "ams_aal_sscop [Recovery exit execs]")


			/** state (Recovery) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Recovery trans conditions]", state4_trans_conds)
			FSM_INIT_COND (AA_Release_Req)
			FSM_TEST_COND (AA_Release_Ind)
			FSM_TEST_LOGIC ("Recovery")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "AA_Release_Req", "", "Recovery", "Outgoing disconn", "tr_34", "ams_aal_sscop [Recovery -> Outgoing disconn : AA_Release_Req / ]")
				FSM_CASE_TRANSIT (1, 0, state0_enter_exec, ;, "AA_Release_Ind", "", "Recovery", "Idle", "tr_42", "ams_aal_sscop [Recovery -> Idle : AA_Release_Ind / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Data Xfer) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "Data Xfer", state5_enter_exec, "ams_aal_sscop [Data Xfer enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Data Xfer enter execs]", state5_enter_exec)
				{
				/* Set the state	*/
				proc_state = AmsC_SSCOP_State_Data_Transfer_Ready;
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"ams_aal_sscop")


			/** state (Data Xfer) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "Data Xfer", "ams_aal_sscop [Data Xfer exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Data Xfer exit execs]", state5_exit_exec)
				{
				/* Analyze the current event			*/
				current_event = ams_sscop_ev_analyze (&current_ev_info_ptr);
				
				switch (current_event)
					{
					/* Higher layer signals								*/
				
					case AmsC_SSCOP_Event_AA_Data_Req:
						{
						/* Insert the data into the transmission queue	*/
						ams_sscop_queue_insert (trans_queue, current_ev_info_ptr->intrpt_data);
						sd_pdu_queued_up = OPC_TRUE;
						break;
						}
				
					case AmsC_SSCOP_Event_AA_Release_Req:
						{
						/* Reset the data transfer timers				*/
						ams_sscop_data_xfer_timers_stop ();
						
						/* Set the connection control seq to 1 and send	*/
						/* an END PDU to the peer						*/
						vt_cc = 1;
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
				
						/* Set the Timer CC								*/
						ams_sscop_timer_start (AmsC_SSCOP_Timer_CC);
						break;
						}
				
					/* PDUs from the Peer								*/
					
					case AmsC_SSCOP_Event_SD:
						{
						/* Process the incoming SD PDU				*/
						ams_sscop_sd_pdu_receive (current_ev_info_ptr);	
						break;
						}
					case AmsC_SSCOP_Event_POLL:
						{
						/* Process the incoming Poll PDU			*/
						ams_sscop_poll_pdu_receive (current_ev_info_ptr);
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						break;
						}
					case AmsC_SSCOP_Event_USTAT:
						{
						ams_sscop_ustat_pdu_receive (current_ev_info_ptr);	
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						break;
						}	
					case AmsC_SSCOP_Event_STAT:
						{
						ams_sscop_stat_pdu_receive (current_ev_info_ptr);
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						break;
						}
					case AmsC_SSCOP_Event_END:
						{
						/* Reset the data transfer timers	*/
						ams_sscop_data_xfer_timers_stop ();
						
						/* Send out an ENDAK PDU 			*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_ENDAK, OPC_NIL);
				
						/* Release Indication to the Application	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Ind, OPC_NIL);
				
						/* Destroy the END PDU that was received	*/
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
						
						/* Transitioning to IDLE state		*/
						break;
						}
				
					case AmsC_SSCOP_Event_BGAK:
					case AmsC_SSCOP_Event_ERAK:
						{
						/* Just transition back to data transfer state 	*/
						/* Ref: Sheet 34 of Figure 20 / Q.2110			*/
						op_pk_destroy (current_ev_info_ptr->intrpt_data);
				
						break;
						}
				
					/* Timer Expiry		*/
				
					case AmsC_SSCOP_Event_Timer_Poll_Expiry:
					case AmsC_SSCOP_Event_Timer_KeepAlive_Expiry:
						{
						/* Sheet 37 of Figure 20/ Q.2110 */
						INCMOD2P24 (vt_poll_seq);
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_POLL, OPC_NIL);
						vt_poll_data = 0;
							
						/* If there is no outstanding acknowledgements	*/
						/* or new data pending receipt of credit SSCOP	*/
						/* enters the transient phase (section 7.6b	of	*/
						/* Q.2110). In this phase the timer Keep Alive 	*/
						/* is started instead of Timer POLL.			*/
						if (vt_ack_seq == vt_send_seq)
						   {
						   /* Start Timer Keep Alive					*/
						   ams_sscop_timer_start (AmsC_SSCOP_Timer_KEEP_ALIVE);
						   }
						else
						   {
						   ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);
						   }
						
						break;
						}
				
					case AmsC_SSCOP_Event_Timer_NoResp_Expiry:
						{
						/* Sheet 37 of figure 20 	*/
						/* Reset data transfer timers	*/
						ams_sscop_timer_stop (AmsC_SSCOP_Timer_POLL);
				
						/* Send END PDU				*/
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_END, OPC_NIL);
				
						/* Send release Indication to the application	*/
						ams_sscop_signal_to_higher_layer_send (AMSC_AA_RELEASE_Ind, OPC_NIL);
						
						/* transition to IDLE state	*/
						break;
						}
					
					case AmsC_SSCOP_Event_Timer_Idle_Expiry:
						{
						/* sheet 37 of figure 20 	*/
						/* Set Timer No-response	*/
						ams_sscop_timer_start (AmsC_SSCOP_Timer_NO_RESPONSE);
				
						INCMOD2P24 (vt_poll_seq);
						ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_POLL, OPC_NIL);
						vt_poll_data = 0;
						ams_sscop_timer_start (AmsC_SSCOP_Timer_POLL);
						break;
						}
						
					case AmsC_SSCOP_Event_BGN:
						{
						/* sheet 35 of figure 20/Q.2110 */
						op_pk_nfd_get (current_ev_info_ptr->intrpt_data, "PDU Parameters", &bgn_pdu_params_ptr); 
						vt_max_send_seq 	= bgn_pdu_params_ptr->N_MR; 
						incoming_conn_seq 	= bgn_pdu_params_ptr->N_SQ; 
						
						/* Check for retransmission. */
						if (ams_sscop_retrans_check (incoming_conn_seq) == OPC_TRUE)
							{
							ams_sscop_pdu_send (AmsC_SSCOP_Pdu_Type_BGAK, OPC_NIL); 
							}
						/* Do nothing for the else case (not duplicate). */
						
						/* Free the memory for PDU Parameters. */
						op_prg_mem_free (bgn_pdu_params_ptr); 
						
						break; 
						}
							
					default:
						{
						ams_sscop_fatal_error ("Unexpected event in Data Xfer State", OPC_NIL);
						break;
						}
					}
				
				/* If the data queued flag is set attempt to send 	*/
				/* the data now. This flag can be set in any of the	*/
				/* following cases,	data_request or ustat received	*/
				if (sd_pdu_queued_up)
					{
					ams_sscop_data_send ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (Data Xfer) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Data Xfer trans conditions]", state5_trans_conds)
			FSM_INIT_COND (AA_Release_Ind || Timer_NoResp_Expiry || END)
			FSM_TEST_COND (AA_Release_Req)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Data Xfer")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "AA_Release_Ind || Timer_NoResp_Expiry || END", "", "Data Xfer", "Idle", "tr_13", "ams_aal_sscop [Data Xfer -> Idle : AA_Release_Ind || Timer_NoResp_Expiry || END / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "AA_Release_Req", "", "Data Xfer", "Outgoing disconn", "tr_20", "ams_aal_sscop [Data Xfer -> Outgoing disconn : AA_Release_Req / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "default", "", "Data Xfer", "Data Xfer", "tr_61", "ams_aal_sscop [Data Xfer -> Data Xfer : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (6, "Init", "ams_aal_sscop [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Init enter execs]", state6_enter_exec)
				{
				/* Initialize self state variables, e.g., own ID, self process ID, etc		*/
				ams_sscop_sv_init ();
				
				/* Initialize the support package	*/
				ams_sscop_sup_init ();
				
				/* The SSCOP process could have been invoked either in response to a 		*/
				/* AA-Establish request or a BGN PDU. All interrupt specific information 	*/
				/* are packaged by the parent process in a current ev info data type and 	*/
				/* passed on to the invoked child processes as arguments of op_pro_invoke	*/
				current_ev_info_ptr = (AmsT_Aal_Current_Ev_Info*) op_pro_argmem_access ();
				
				if (current_ev_info_ptr == OPC_NIL)
					{
					/* Print out an error message indicating that the interrupt information	*/
					/* was not passed on by the parent										*/
					op_sim_end (err_msg_str, "In Init Enter Execs", 
								"Unable to get argument memory", OPC_NIL);
					}
				
				/* Note: The pointer to the current event information is ephmeral. The 	*/
				/* parent process will either release it immediately or reuse it for	*/
				/* the next interrupt. In any case the memory area itself is not to be 	*/
				/* stored as some state information by the child processes.				*/ 
				current_event = ams_sscop_ev_analyze (&current_ev_info_ptr); 
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (Init) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "Init", "ams_aal_sscop [Init exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Init exit execs]", state6_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (Init) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_sscop [Init trans conditions]", state6_trans_conds)
			FSM_INIT_COND (AA_Estab_Req)
			FSM_TEST_COND (BGN)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Init")
			FSM_PROFILE_SECTION_OUT (state6_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "AA_Estab_Req", "", "Init", "Outgoing Conn", "tr_69", "ams_aal_sscop [Init -> Outgoing Conn : AA_Estab_Req / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "BGN", "", "Init", "Incoming Conn", "tr_71", "ams_aal_sscop [Init -> Incoming Conn : BGN / ]")
				FSM_CASE_TRANSIT (2, 0, state0_enter_exec, ;, "default", "", "Init", "Idle", "tr_74", "ams_aal_sscop [Init -> Idle : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (6,"ams_aal_sscop")
		}
	}




void
_op_ams_aal_sscop_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_aal_sscop_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		if (SSCOP_TRACE_ACTIVE ("state"))
			{
			/* Current State of the process		*/
			printf ("State	:  %d\n\n",  proc_state);
			/* Print out the start variables	*/
			printf ("Transmitter State Variables:\n");
			printf ("VT(S)	:	%d\n", vt_send_seq);
			printf ("VT(A)	:	%d\n", vt_ack_seq);
			printf ("VT(PS)	:	%d\n", vt_poll_seq);
			printf ("VT(MS)	:	%d\n", vt_max_send_seq);
			printf ("VT(PD)	: 	%d\n", vt_poll_data);
			printf ("Max PD	:	%d\n", vt_max_poll_data);
		
			printf ("Receiver State Variables:\n");
			printf ("VR(R)	:	%d\n", vr_receive_seq);
			printf ("VR(H)	: 	%d\n", vr_highest_seq);
			printf ("VR(MR)	:	%d\n", vr_max_receive_seq);
		
			printf ("---End of State Information ----\n");
			}
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_aal_sscop_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_aal_sscop_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_aal_sscop_svar function. */
#undef my_id
#undef my_node_id
#undef my_prohandle
#undef my_pro_id
#undef higher_layer_module_id
#undef to_higher_layer_strm_index
#undef err_msg_str
#undef aal_conn_prohandle_ptr
#undef proc_state
#undef vt_send_seq
#undef vt_poll_seq
#undef vt_ack_seq
#undef vt_poll_ack
#undef vt_max_send_seq
#undef vt_poll_data
#undef vt_max_poll_data
#undef vt_cc
#undef vt_max_cc
#undef vt_conn_seq
#undef vr_receive_seq
#undef vr_highest_seq
#undef vr_max_receive_seq
#undef vr_conn_seq
#undef max_stat
#undef trans_queue
#undef trans_buf
#undef retrans_queue
#undef receive_buf
#undef timer_poll_evh
#undef timer_poll_value
#undef timer_noresp_evh
#undef timer_noresp_value
#undef timer_idle_evh
#undef timer_idle_value
#undef timer_keepalive_evh
#undef timer_keepalive_value
#undef timer_cc_evh
#undef timer_cc_value
#undef atm_connection_handle
#undef to_aal_conn_ev_info_ptr
#undef sd_pdu_queued_up
#undef ams_sscop_clear_buffers
#undef credit
#undef poll_after_retrans
#undef sscop_sim_eff_mode_enabled
#undef timer_idle_active

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_aal_sscop_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_aal_sscop_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_aal_sscop)",
		sizeof (ams_aal_sscop_state));
	*init_block_ptr = 12;

	FRET (obtype)
	}

VosT_Address
_op_ams_aal_sscop_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_aal_sscop_state * ptr;
	FIN_MT (_op_ams_aal_sscop_alloc (obtype))

	ptr = (ams_aal_sscop_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_aal_sscop [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_aal_sscop_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_aal_sscop_state		*prs_ptr;

	FIN_MT (_op_ams_aal_sscop_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_aal_sscop_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("higher_layer_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->higher_layer_module_id);
		FOUT
		}
	if (strcmp ("to_higher_layer_strm_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_higher_layer_strm_index);
		FOUT
		}
	if (strcmp ("err_msg_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->err_msg_str);
		FOUT
		}
	if (strcmp ("aal_conn_prohandle_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aal_conn_prohandle_ptr);
		FOUT
		}
	if (strcmp ("proc_state" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->proc_state);
		FOUT
		}
	if (strcmp ("vt_send_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_send_seq);
		FOUT
		}
	if (strcmp ("vt_poll_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_poll_seq);
		FOUT
		}
	if (strcmp ("vt_ack_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_ack_seq);
		FOUT
		}
	if (strcmp ("vt_poll_ack" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_poll_ack);
		FOUT
		}
	if (strcmp ("vt_max_send_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_max_send_seq);
		FOUT
		}
	if (strcmp ("vt_poll_data" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_poll_data);
		FOUT
		}
	if (strcmp ("vt_max_poll_data" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_max_poll_data);
		FOUT
		}
	if (strcmp ("vt_cc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_cc);
		FOUT
		}
	if (strcmp ("vt_max_cc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_max_cc);
		FOUT
		}
	if (strcmp ("vt_conn_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vt_conn_seq);
		FOUT
		}
	if (strcmp ("vr_receive_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vr_receive_seq);
		FOUT
		}
	if (strcmp ("vr_highest_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vr_highest_seq);
		FOUT
		}
	if (strcmp ("vr_max_receive_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vr_max_receive_seq);
		FOUT
		}
	if (strcmp ("vr_conn_seq" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vr_conn_seq);
		FOUT
		}
	if (strcmp ("max_stat" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_stat);
		FOUT
		}
	if (strcmp ("trans_queue" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->trans_queue);
		FOUT
		}
	if (strcmp ("trans_buf" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->trans_buf);
		FOUT
		}
	if (strcmp ("retrans_queue" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->retrans_queue);
		FOUT
		}
	if (strcmp ("receive_buf" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->receive_buf);
		FOUT
		}
	if (strcmp ("timer_poll_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_poll_evh);
		FOUT
		}
	if (strcmp ("timer_poll_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_poll_value);
		FOUT
		}
	if (strcmp ("timer_noresp_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_noresp_evh);
		FOUT
		}
	if (strcmp ("timer_noresp_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_noresp_value);
		FOUT
		}
	if (strcmp ("timer_idle_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_idle_evh);
		FOUT
		}
	if (strcmp ("timer_idle_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_idle_value);
		FOUT
		}
	if (strcmp ("timer_keepalive_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_keepalive_evh);
		FOUT
		}
	if (strcmp ("timer_keepalive_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_keepalive_value);
		FOUT
		}
	if (strcmp ("timer_cc_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_cc_evh);
		FOUT
		}
	if (strcmp ("timer_cc_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_cc_value);
		FOUT
		}
	if (strcmp ("atm_connection_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_connection_handle);
		FOUT
		}
	if (strcmp ("to_aal_conn_ev_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_aal_conn_ev_info_ptr);
		FOUT
		}
	if (strcmp ("sd_pdu_queued_up" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sd_pdu_queued_up);
		FOUT
		}
	if (strcmp ("ams_sscop_clear_buffers" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ams_sscop_clear_buffers);
		FOUT
		}
	if (strcmp ("credit" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->credit);
		FOUT
		}
	if (strcmp ("poll_after_retrans" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->poll_after_retrans);
		FOUT
		}
	if (strcmp ("sscop_sim_eff_mode_enabled" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sscop_sim_eff_mode_enabled);
		FOUT
		}
	if (strcmp ("timer_idle_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->timer_idle_active);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

