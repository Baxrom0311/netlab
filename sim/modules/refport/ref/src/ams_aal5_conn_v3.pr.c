/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_aal5_conn_v3.pr.c (67716 bytes, 1761 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_aal5_conn_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_aal5_conn_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_sim_attr_cache.h>
#include <ams_aal_interfaces.h>

/* Define interrupt code for self-interrupts scheduled for sending ATM payloads. */
#define AMSC_AAL5_CONN_ATM_PAYLOAD_SEND		-1

/* Defines for transition conditions. */
#define DATA_REQ			((!release) && (intrpt_type == OPC_INTRPT_STRM))

#define FROM_ATM_DATA		(DATA_REQ && (intrpt_strm == module_data_ptr->from_atm_stream_index))

#define TO_ATM_DATA			(DATA_REQ && (intrpt_strm != module_data_ptr->from_atm_stream_index))

#define SSCOP_PDU			((!release) && (aal_argmem_ptr != OPC_NIL))

#define PAYLOAD_SEND_TIMER	((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == AMSC_AAL5_CONN_ATM_PAYLOAD_SEND))

/* Define the minimum allowable PCR value for a connection. */
#define AMSC_AAL5_PCR_MINIMUM		100.0

/* Defines for SDU types. */
#define	AMSC_AAL5_SSCOP_SDU			1
#define	AMSC_AAL5_APL_SDU			0

/* Defines for trace statements. */
#define LTRACE_ACTIVE	(debug_mode &&								\
						 (op_prg_odb_ltrace_active ("ams") ||		\
						  op_prg_odb_ltrace_active ("ams_aal") || 	\
						  op_prg_odb_ltrace_active ("ams_aal5_conn")))


#define LTRACE_CONNECT_ACTIVE 	(op_prg_odb_ltrace_active ("connect"))

/* Global statistics data structures. */
Boolean ams_aal5_ete_data_init = OPC_TRUE;
AmsT_Stat_Data	ams_aal5_ete_data_global;

/* Procedure declarations. */
static Packet*		ams_aal5_conn_cpcs_pdu_create (Packet* appl_pkptr, int user_to_user);
static void			ams_aal5_conn_cpcs_pdu_send (Packet* cpcs_pdu, int payload_type);
static void			ams_aal5_error (const char*, const char*, const char*);
static void			ams_aal5_conn_send_atm_payload ();
static void			ams_aal5_conn_pk_send (Packet* seg_pkptr, int payload_type);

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
	Prohandle	              		my_prohandle                                    ;	/* Self process handle */
	Prohandle	              		my_par_prohandle                                ;	/* Parent process handle */
	int	                    		my_pro_id                                       ;	/* Self process ID */
	AalT_Ptc*	              		ptc_mem_ptr                                     ;
	AalT_Module_Data*	      		module_data_ptr                                 ;
	AtmT_Connection_Handle	 		atm_connection_handle                           ;	/* ATM connection handle for this connection  */
	int	                    		to_apl_stream_index                             ;
	int	                    		from_apl_stream_index                           ;
	char	                   		pid_string [128]                                ;
	Boolean	                		debug_mode                                      ;
	Sbhandle	               		segmentation_buffer                             ;
	Sbhandle	               		reassembly_buffer                               ;
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;
	double	                 		segmentation_time                               ;
	Prohandle*	             		saal_prohandle_ptr                              ;
	Boolean	                		sscop_prohandle_stored                          ;
	double	                 		seg_delay                                       ;
	Boolean	                		compound_cell_mode_is_enabled                   ;
	AmsT_Stat_Data	         		ams_aal5_ete_data_local                         ;
	Stathandle	             		global_ete_shandle                              ;
	Stathandle	             		global_ete_var_shandle                          ;
	Stathandle	             		ete_shandle                                     ;
	Stathandle	             		ete_var_shandle                                 ;
	Boolean	                		segment_send_scheduled                          ;	/* Indicates whether a packet (i.e., an ATM cell payload) send  */
	                        		                                                	/* event is scheduled.                                          */
	Evhandle	               		segment_send_evh                                ;	/* Indicates whether an ATM payload send event is scheduled.  */
	List*	                  		cpcs_pdu_list_ptr                               ;	/* List to contain CPCS PDUs to be sent.  */
	int	                    		cpcs_pdu_list_size                              ;	/* Size of list to contain CPCS PDUs to be sent.  */
	int	                    		cpcs_pdu_PT_field_index                         ;	/* Represents the next index available in the CPCS PDU to          */
	                        		                                                	/* temporarily set "payload type" information before sending the   */
	                        		                                                	/* payload to ATM layer -- used only when in "compund cell mode".  */
	                        		                                                	/*                                                                 */
	} ams_aal5_conn_v3_state;

#define my_prohandle            		op_sv_ptr->my_prohandle
#define my_par_prohandle        		op_sv_ptr->my_par_prohandle
#define my_pro_id               		op_sv_ptr->my_pro_id
#define ptc_mem_ptr             		op_sv_ptr->ptc_mem_ptr
#define module_data_ptr         		op_sv_ptr->module_data_ptr
#define atm_connection_handle   		op_sv_ptr->atm_connection_handle
#define to_apl_stream_index     		op_sv_ptr->to_apl_stream_index
#define from_apl_stream_index   		op_sv_ptr->from_apl_stream_index
#define pid_string              		op_sv_ptr->pid_string
#define debug_mode              		op_sv_ptr->debug_mode
#define segmentation_buffer     		op_sv_ptr->segmentation_buffer
#define reassembly_buffer       		op_sv_ptr->reassembly_buffer
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define segmentation_time       		op_sv_ptr->segmentation_time
#define saal_prohandle_ptr      		op_sv_ptr->saal_prohandle_ptr
#define sscop_prohandle_stored  		op_sv_ptr->sscop_prohandle_stored
#define seg_delay               		op_sv_ptr->seg_delay
#define compound_cell_mode_is_enabled		op_sv_ptr->compound_cell_mode_is_enabled
#define ams_aal5_ete_data_local 		op_sv_ptr->ams_aal5_ete_data_local
#define global_ete_shandle      		op_sv_ptr->global_ete_shandle
#define global_ete_var_shandle  		op_sv_ptr->global_ete_var_shandle
#define ete_shandle             		op_sv_ptr->ete_shandle
#define ete_var_shandle         		op_sv_ptr->ete_var_shandle
#define segment_send_scheduled  		op_sv_ptr->segment_send_scheduled
#define segment_send_evh        		op_sv_ptr->segment_send_evh
#define cpcs_pdu_list_ptr       		op_sv_ptr->cpcs_pdu_list_ptr
#define cpcs_pdu_list_size      		op_sv_ptr->cpcs_pdu_list_size
#define cpcs_pdu_PT_field_index 		op_sv_ptr->cpcs_pdu_PT_field_index

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_aal5_conn_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_aal5_conn_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static Packet*
ams_aal5_conn_cpcs_pdu_create (Packet* sdu, int user_to_user)
	{
	int			sdu_size;
	int			sdu_bytes;
	int			pdu_data_bytes;
	int			total_pdu_bytes;
	Packet*		the_pdu;

	/** Encapsulate the SDU into an AAL5 CPCS PDU. **/
	FIN (ams_aal5_conn_cpcs_pdu_create (sdu, user_to_user));

	/* Create the AAL5 CPCS PDU packet.					*/
	the_pdu = op_pk_create_fmt ("ams_aal5_cpcs_pdu");
	if (the_pdu == OPC_NIL)
		ams_aal5_error ("Unable to create AAL5 CPCS PDU packet.", OPC_NIL, OPC_NIL);

	/* Determine the total size of the SDU.				*/
	sdu_size = (int) op_pk_total_size_get (sdu);

	/* Set the payload field of the PDU to the SDU.		*/
	if (op_pk_nfd_set (the_pdu, "payload", sdu) == OPC_COMPCODE_FAILURE)
		ams_aal5_error ("Unable to set payload field in PDU.", OPC_NIL, OPC_NIL);

	/* Set the 'user_to_user' field.					*/
	if (op_pk_nfd_set (the_pdu, "UU", user_to_user) == OPC_COMPCODE_FAILURE)
		ams_aal5_error ("Unable to set user_to_user field.", OPC_NIL, OPC_NIL);

	/* Determine the number of bytes in the SDU.		*/
	sdu_bytes = sdu_size / 8;

	/* Determine the number of bytes in the SDU plus	*/
	/* the number of AAL5 CPCS PDU information bytes.	*/
	pdu_data_bytes = sdu_bytes + 8;

	/* The total number of bytes in the PDU is at least	*/
	/* the number of PDU data bytes.  A padding of 0 to	*/
	/* 47 pad bytes must be added so that the PDU is	*/
	/* a multiple of 48 bytes long.						*/
	if ((pdu_data_bytes % 48) == 0)
		total_pdu_bytes = pdu_data_bytes;
	else
		total_pdu_bytes = ((int)(pdu_data_bytes / 48) + 1) * 48;

	/* The total size in bits is the number of bytes	*/
	/* times 8 bits per byte.							*/
	op_pk_total_size_set (the_pdu, (total_pdu_bytes*8));
	
	FRET (the_pdu);
	}

static void
ams_aal5_conn_cpcs_pdu_send (Packet* cpcs_pdu_ptr, int payload_type)
	{
	double			curr_sim_time;
	int				segment_count;
	Packet*			seg_pkptr;
	Boolean			first_cell_flag;

	/** This procedure segments and sends the CPCS PDU packet to	**/
	/** the ATM layer.  											**/
	FIN (ams_aal5_conn_cpcs_pdu_send (cpcs_pdu_ptr, payload_type));
	
	/* Cache the simulation time.	*/
	curr_sim_time = op_sim_time ();

	/* If the current simulation time is greater than the	*/
	/* "segmentation_time', update the "segmentation_time"	*/
	if (curr_sim_time > segmentation_time)
		{
		segmentation_time = curr_sim_time;
		}

	/* If the "simple cell" mode is enabled, segment the CPCS PDU	*/
	/* into many ATM cell data segments. If the "compound cell"		*/
	/* mode is enabled, do not segment the CPCS PDU into segments.	*/
	/* The lower layers will handle the large segment.				*/
	if (compound_cell_mode_is_enabled == OPC_FALSE)
		{
		/* The simulation is in 'simple cell' mode. Insert the packet into	*/
		/* the buffer for segmentation.										*/
		op_sar_segbuf_pk_insert (segmentation_buffer, cpcs_pdu_ptr, 0);
		first_cell_flag = OPC_TRUE;

		/* Create the ATM data payload units and insert them in the segment	*/
		/* list to be sent to the ATM layer (at the segmentation rate.)		*/
		/* While there are bits left, send data segments to	*/
		/* the ATM layer. 									*/
		while (op_sar_buf_size (segmentation_buffer) > 0)
			{
			/* Obtain the data segment. 					*/
			seg_pkptr = op_sar_srcbuf_seg_remove (segmentation_buffer, AMSC_ATM_CELL_DATA_SIZE);

			/* If the payload is of type signal send it out	*/
			/* immediately									*/
			if (payload_type == AMSC_ATM_PAYLOAD_TYPE_SIGNAL)
				{
				/* Send the packet to the ATM layer. */
				ams_aal5_conn_pk_send (seg_pkptr, payload_type);
				}
			else
				{
				/* Attach the payload type information with this packet -- this	*/
				/* will be set in the ICI installed when the actual segments	*/
				/* are sent to the ATM layer.									*/
				
				/* Mark the placement of the cell in the frame. A cell that is 	*/
				/* both the EOP and SOP is marked as EOP.						*/
				if (op_sar_buf_size (segmentation_buffer) == 0)
					{
					/* End Of Packet */
					payload_type = AMSC_ATM_PAYLOAD_TYPE_DATA_EOP;
					}
				else if (first_cell_flag)
					{
					/* Start Of Packet */
					payload_type = AMSC_ATM_PAYLOAD_TYPE_DATA_SOP;
					first_cell_flag = OPC_FALSE;
					}
				else
					{
					/* Continuation Of Packet */
					payload_type = AMSC_ATM_PAYLOAD_TYPE_DATA_COP;
					}
				
				op_pk_fd_set (seg_pkptr, 0, OPC_FIELD_TYPE_INTEGER, payload_type, 0);			
                    
				/* Insert the data segment in the to-be-sent ATM payload list.	*/
				/* Packets will be removed at every segmentation delay interval	*/
				op_prg_list_insert (cpcs_pdu_list_ptr, seg_pkptr, OPC_LISTPOS_TAIL);
				cpcs_pdu_list_size++;
				}
			}

		/* Schedule an event to start sending the ATM cell paylaods. These	*/
		/* occur at every "seg_delay" intervals to provide rate control.	*/
		/* Do this only if the current segment payload type is DATA			*/
		if  ((AMSC_ATM_PAYLOAD_TYPE_DATA_MASK(payload_type) == AMSC_ATM_PAYLOAD_TYPE_DATA)  &&
			(segment_send_scheduled == OPC_FALSE))
			{
			/* Set the time at which the segment will be sent.	*/
			segmentation_time = segmentation_time + seg_delay;

			/* Schedule an event to send the segment.	*/
			segment_send_scheduled = OPC_TRUE;
			segment_send_evh = op_intrpt_schedule_self (segmentation_time, AMSC_AAL5_CONN_ATM_PAYLOAD_SEND);
			}
		}
	else
		{
		/* The simulation is in "compound cell" mode. Send the entire CPCS PDU	*/
		/* as one segment. Note that the entire CPCS PDU is sent at the			*/
		/* segmentation time - the "compound cell" mode models the delays in	*/
		/* the network by using the latency of the 'first' virtual segment in	*/
		/* the compound segment, while preserving the resource allocations,		*/
		/* such as segmentation and transmission bandwidths.					*/

		/* Determine if a previously received CPCS PDU send is scheduled.		*/
		if (payload_type == AMSC_ATM_PAYLOAD_TYPE_SIGNAL)
			{
			/* Send the segment to the lower layer								*/
			ams_aal5_conn_pk_send (cpcs_pdu_ptr, payload_type);
			}
		else if (segment_send_scheduled == OPC_FALSE)
			{
			/* Compute how many ATM data segments would have been generated.	*/
			segment_count = (int) op_pk_total_size_get (cpcs_pdu_ptr) / AMSC_ATM_CELL_DATA_SIZE;

			/* Attach the payload type information with this packet -- this	*/
			/* will be set in the ICI installed when the actual segments	*/
			/* are sent to the ATM layer.									*/
			
			/* Set the payload_type of the compound cell as if it were the last cell of the frame */
			payload_type |= AMSC_ATM_PAYLOAD_TYPE_DATA_EOP;               
			
			op_pk_fd_set (cpcs_pdu_ptr, cpcs_pdu_PT_field_index, OPC_FIELD_TYPE_INTEGER, payload_type, 0);

			/* Insert the data segment in the to-be-sent ATM payload list.	*/
			/* Packets will be removed at every segmentation delay interval	*/
			op_prg_list_insert (cpcs_pdu_list_ptr, cpcs_pdu_ptr, OPC_LISTPOS_TAIL);
			cpcs_pdu_list_size++;

			/* Update the "segmentation_time" based on the "seg_delay" and	*/
			/* all virtual segments. The "segmentation time" value used for	*/
			/* sending the packet over to the ATM layer is set like this to	*/
			/* incorporate the fact that the whole message is sent after	*/
			/* accounting for the segmentation time due to all segments.	*/
			segmentation_time = segmentation_time + (seg_delay * segment_count);

			/* Schedule an interrupt for what the actual segmentation time	*/
			/* would have been.												*/
			segment_send_evh = op_intrpt_schedule_self (segmentation_time, AMSC_AAL5_CONN_ATM_PAYLOAD_SEND);
			segment_send_scheduled = OPC_TRUE;
			}
		else
			{
			/* Attach the payload type information with this packet -- this	*/
			/* will be set in the ICI installed when the actual segments	*/
			/* are sent to the ATM layer.									*/
			
			/* Set the payload_type of the compound cell as if it were the last cell of the frame */
			payload_type |= AMSC_ATM_PAYLOAD_TYPE_DATA_EOP;       
			
			op_pk_fd_set (cpcs_pdu_ptr, cpcs_pdu_PT_field_index, OPC_FIELD_TYPE_INTEGER, payload_type, 0);

			/* Store the CPCS PDU packet in a buffer. It will be scheduled	*/
			/* for service when the previously scheduled segment(s) are		*/
			/* sent to the ATM layer.										*/
			op_prg_list_insert (cpcs_pdu_list_ptr, cpcs_pdu_ptr, OPC_LISTPOS_TAIL);
			cpcs_pdu_list_size++;
			}
		}
		
	FOUT;
	}

static void
ams_aal5_conn_send_atm_payload ()
	{
	double			curr_sim_time;
	Packet*			seg_pkptr;
	int				segment_count;
	Packet*			next_cpcs_pdu_ptr;
	int				payload_type;

	/** Send the packet (ATM cell payload) for which the current	**/
	/** interrupt was scheduled. Schedule the next packet send, if	**/
	/** there is more data in the segmentation buffer.				**/
	FIN (ams_aal5_conn_send_atm_payload ());

	/* Cache the simulation time.	*/
	curr_sim_time = op_sim_time ();

	/* If the current simulation time is greater than the	*/	
	/* "segmentation_time', update the "segmentation_time"	*/
	if (curr_sim_time > segmentation_time)
		{
		segmentation_time = curr_sim_time;
		}

	/* Send ATM payload to the lower layers based on the ATM cell	*/
	/* mode -- simple cell or compound cell mode.					*/
	if (compound_cell_mode_is_enabled == OPC_FALSE)
		{
		seg_pkptr = (Packet *) op_prg_list_remove (cpcs_pdu_list_ptr, OPC_LISTPOS_HEAD);
		cpcs_pdu_list_size--;

		/* Obtain the payload type of this ATM payload and then strip	*/
		/* this information of the ATM payload packet (as it was simply	*/
		/* maintained to be used at this stage and is not required now)	*/
		op_pk_fd_get (seg_pkptr, cpcs_pdu_PT_field_index, &payload_type);
		op_pk_fd_strip (seg_pkptr, cpcs_pdu_PT_field_index);

		/* Send the packet to the ATM layer. */
		ams_aal5_conn_pk_send (seg_pkptr, payload_type);

		/* Determine if there is more data in the segmentation buffer.	*/
		if (cpcs_pdu_list_size > 0)
			{
			/* More data needs to be sent. Determine the next time at	*/
			/* which an ATM cell payload can be sent to the ATM layer	*/
			/* and scedhule an interrupt for that time.	Note that this	*/
			/* time is a function of the segmentation delay.			*/
			segmentation_time = segmentation_time + seg_delay;

			/* Schedule an event to send the segment.	*/
			segment_send_evh = op_intrpt_schedule_self (segmentation_time, AMSC_AAL5_CONN_ATM_PAYLOAD_SEND);
			segment_send_scheduled = OPC_TRUE;
			}
		else
			{
			/* The segmentation buffer is empty. No segments need to be sent.	*/
			segment_send_scheduled = OPC_FALSE;
			}
		}
	else
		{
		/* Compound cell mode is used. Obtain the CPCS PDU.	*/
		seg_pkptr = (Packet *) op_prg_list_remove (cpcs_pdu_list_ptr, OPC_LISTPOS_HEAD);
		cpcs_pdu_list_size--;

		/* Obtain the payload type of this ATM payload and then strip	*/
		/* this information of the ATM payload packet (as it was simply	*/
		/* maintained to be used at this stage and is not required now)	*/
		op_pk_fd_get (seg_pkptr, cpcs_pdu_PT_field_index, &payload_type);
		op_pk_fd_strip (seg_pkptr, cpcs_pdu_PT_field_index);

		/* Send the packet to the ATM layer. */
		ams_aal5_conn_pk_send (seg_pkptr, payload_type);

		/* Determine if there are more CPCS PDUs to be sent.	*/
		if (cpcs_pdu_list_size > 0)
			{
			/* Access the next CPCS PDU to be sent.	*/
			next_cpcs_pdu_ptr = (Packet *) op_prg_list_access (cpcs_pdu_list_ptr, OPC_LISTPOS_HEAD);

			/* Compute how many ATM data segments would have been generated.	*/
			segment_count = (int) op_pk_total_size_get (next_cpcs_pdu_ptr) / AMSC_ATM_CELL_DATA_SIZE;
	
			/* Update the "segmentation_time" based on the "seg_delay" and	*/
			/* all virtual segments. The "segmentation time" value used for	*/
			/* sending the packet over to the ATM layer is set like this to	*/
			/* incorporate the fact that the whole message is sent after	*/
			/* accounting for the segmentation time due to all segments.	*/
			segmentation_time = segmentation_time + (seg_delay * segment_count);

			/* Schedule an interrupt for what the actual segmentation time	*/
			/* would have been.												*/			
			segment_send_evh = op_intrpt_schedule_self (segmentation_time, AMSC_AAL5_CONN_ATM_PAYLOAD_SEND);
			segment_send_scheduled = OPC_TRUE;
			}
		else
			{
			/* The CPCS PDU list is empty. No segments need to be sent.	*/
			segment_send_scheduled = OPC_FALSE;
			}
		}

	FOUT;
	}

static void
ams_aal5_conn_pk_send (Packet* seg_pkptr, int payload_type)
	{
	/** Sets appropriate information in the ICI and send packets to	**/
	/** the ATM layer for further processing.						**/
	FIN (ams_aal5_conn_pk_send (seg_pkptr, payload_type));

	/* Set the primitive to Unit_Data					*/
	op_ici_attr_set (ptc_mem_ptr->intf_iciptr, "primitive", AMSC_AA_DATA_Ind);

	/* Set the payload type in interface ICI			*/
	op_ici_attr_set (ptc_mem_ptr->intf_iciptr, "payload type", payload_type);
	
	/* Install the handle iciptr to the ATM before		*/
	/* sending the data segments.						*/
	op_ici_install (ptc_mem_ptr->intf_iciptr);

	/* Send the packet to ATM layer. This packet represents	*/
	/* an ATM cell payload.									*/
	op_pk_send_forced (seg_pkptr, module_data_ptr->to_atm_stream_index);

	FOUT
	}

static void
ams_aal_shared_mem_initialize (AmsT_Aal_Current_Ev_Info* cur_ev_info_ptr)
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

static void
ams_aal5_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_aal5_error (msg0, msg1, msg2));

	op_sim_end ("Error in AAL5 connection process (ams_aal5_conn_v2):",
		msg0, msg1, msg2);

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
	void ams_aal5_conn_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_aal5_conn_v3_init (int * init_block_ptr);
	void _op_ams_aal5_conn_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_aal5_conn_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_aal5_conn_v3_alloc (VosT_Obtype, int);
	void _op_ams_aal5_conn_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_aal5_conn_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_aal5_conn_v3 ());

		{
		/* Temporary Variables */
		Objid			apl_stream_id;
		Objid			my_id;
		Packet*			pkptr;
		Packet*			cpcs_pdu_ptr;
		int				user_to_user;
		AmsT_Aal_Current_Ev_Info* aal_argmem_ptr;
		int				release;
		Ici*			sscop_iciptr;
		double			pcr = 0.0;
		double			ete_delay;
		Evhandle		evh;
		int				intrpt_type;
		int				intrpt_strm;
		int				intrpt_code;
		int				payload_type;
		Packet*			test_cpcs_pdu_pkptr;
		AmsT_Traf_Contract*	traffic_contract_ptr;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_aal5_conn_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (setup) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "setup", "ams_aal5_conn_v3 [setup enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [setup enter execs]", state0_enter_exec)
				{
				/* Determine the prohandle of this process as well as	*/
				/* the object IDs of the containing module and node.	*/
				my_prohandle = op_pro_self ();
				my_pro_id = op_pro_id (my_prohandle);
				my_id = op_id_self ();
				my_par_prohandle = op_pro_parent (my_prohandle);
				
				/* Determine the process ID display string.				*/
				sprintf (pid_string, "ams_aal5_conn PID (%d)", my_pro_id);
				
				/* Determine whether or not the simulation is in debug	*/
				/* mode.  Trace statement are only enabled when the		*/
				/* simulation is in debug mode.							*/
				debug_mode = op_sim_debug ();
				
				/* Create the segmentation and reassembly buffers. */
				segmentation_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_SEG_PAD);
				reassembly_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);
				
				/* Set a timer for the reassembly buffer so that if there	*/
				/* is cell loss and a particular sequence is not received	*/
				/* the buffer will be flushed of all the old cells			*/
				op_sar_buf_options_set (reassembly_buffer, OPC_SAR_BUF_OPT_FLUSH_TIMED | OPC_SAR_BUF_OPT_FLUSH_AUTO, 600.0);
				
				/* Obtain the module data information, which was created	*/
				/* by the AAL dispatch process and stored as module-wide	*/
				/* memory.													*/
				module_data_ptr = (AalT_Module_Data*) op_pro_modmem_access ();
				if (module_data_ptr == OPC_NIL)
					ams_aal5_error ("Unable to get AAL dispatch information from module memory.", OPC_NIL, OPC_NIL);
				nbr_data_ptr = module_data_ptr->neighbor_data_ptr;
				
				/* Obtain the parent data information, which was created by	*/
				/* the SAAL process and stored as parent memory.			*/
				ptc_mem_ptr = (AalT_Ptc*) op_pro_parmem_access ();
				if (ptc_mem_ptr == OPC_NIL)
					ams_aal5_error ("Unable to get SAAL information from parent memory.", OPC_NIL, OPC_NIL);
				
				/* Store the aal prohandle in the aal handle ICI			*/
				op_ici_attr_set (ptc_mem_ptr->aal_handle_iciptr, "aal prohandle", &my_prohandle);
				
				/* Get the atm connection handle from the shared memory		*/
				atm_connection_handle = ptc_mem_ptr->atm_conn_handle;
				
				/*  Create an interface ICI that will used for				*/
				/* all communication between the AAL and the higher and 	*/
				/* lower layers.											*/
				ptc_mem_ptr->intf_iciptr = op_ici_create (AMSC_CONN_ICI);
				op_ici_attr_set (ptc_mem_ptr->intf_iciptr, "atm conn handle", atm_connection_handle);
				
				/* The SSCOP process would not have been started yet. Set	*/
				/* an indication that SSCOP is not initialized				*/
				sscop_prohandle_stored = OPC_FALSE;
				
				/* Verify that the minimum PCR is guaranteed for each 		*/
				/* direction, since the SAAL process currently uses the		*/
				/* AAL connection it is setting up to transmit the SAAL 	*/
				/* messages.  Strictly speaking, there should be an 		*/
				/* independent AAL connection for transmitting and 			*/
				/* receiving SAAL messages between the calling and called	*/
				/* SAAL entities.											*/
				ptc_mem_ptr->atm_signal_time_ptr = &segmentation_time;
				
				/* Get the traffic contract from the connection handle		*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_TRAF_CONTRACT_PTR,
										&traffic_contract_ptr);
				if (traffic_contract_ptr == OPC_NIL)
					{
					ams_aal5_error ("Unable to get traffic contract from Connection Handle",
									OPC_NIL, OPC_NIL);
					}
				
				/* Determine the segmentation delay.						*/
				/* If the process model attribute 'SAR rate' is less than	*/
				/* or equal to 0.0, then  use the 'PCR' of the connection.	*/
				/* Otherwise, use the 'SAR rate'.							*/
				/* Note that the PCR (peak cell rate) is in bits/sec and	*/
				/* the SAR rate is in segments per second.					*/
				if (ptc_mem_ptr->seg_rate <= 0.0)
					{
					/* Determine which peak cell rate specification to use.	*/
					/* If this is the source, then use the 'calling' PCR;	*/
					/* if this is the dest, then use the 'called' PCR.		*/
					if (ptc_mem_ptr->calling_node == OPC_TRUE &&
						traffic_contract_ptr != OPC_NIL)
						{
						/* This is the source node. */
						pcr = traffic_contract_ptr->calling_ctd.src_traf_desc.pcr;
						}
					else 
						{
						/* This is the destination node. */
						if (traffic_contract_ptr != OPC_NIL)
							{
							pcr = traffic_contract_ptr->called_ctd.src_traf_desc.pcr;
							}
						}
				
					/* If the PCR is less than 0.0, set to the				*/
					/* minimum PCR value									*/
					if (pcr <= 0.0)
						pcr = AMSC_AAL5_PCR_MINIMUM;
				 
					/* Compute the segmentation delay using the PCR and the	*/
					/* ATM cell data size.									*/
					seg_delay = (1.0 / pcr);
					}
				else
					{
					seg_delay = (1.0 / ptc_mem_ptr->seg_rate);
					}
				
				/* Determine the stream indices to and from the APL layer.	*/
				apl_stream_id = op_topo_connect (my_id, ptc_mem_ptr->apl_module_id, OPC_OBJTYPE_STRM, 0);
				if (apl_stream_id == OPC_OBJID_INVALID)
					ams_aal5_error ("Unable to get object ID of stream to APL layer.", OPC_NIL, OPC_NIL);
				if (op_ima_obj_attr_get (apl_stream_id, "src stream", &to_apl_stream_index) == OPC_COMPCODE_FAILURE)
					ams_aal5_error ("Unable to get source index of stream to APL layer.", OPC_NIL, OPC_NIL);
				 
				apl_stream_id = op_topo_connect (ptc_mem_ptr->apl_module_id, my_id, OPC_OBJTYPE_STRM, 0);
				if (apl_stream_id == OPC_OBJID_INVALID)
					ams_aal5_error ("Unable to get object ID of stream from APL layer.", OPC_NIL, OPC_NIL);
				if (op_ima_obj_attr_get (apl_stream_id, "dest stream", &from_apl_stream_index) == OPC_COMPCODE_FAILURE)
					ams_aal5_error ("Unable to get destination index of stream from APL layer.", OPC_NIL, OPC_NIL);
				
				/* Set the 'segmentation_time'.  This is the time at which	*/
				/* the next segment can be sent.							*/
				segmentation_time = op_sim_time ();
				
				/* Determine if the 'compound cell' efficiency is enabled. 	*/
				compound_cell_mode_is_enabled = ams_atm_compound_cell_sim_attr_get (OPC_FALSE);
				
				/* Create a list to contain CPCS PDUs to be sent. Packets are	*/
				/* stored in this list until its time for them to be sent.		*/
				cpcs_pdu_list_ptr = op_prg_list_create ();
				
				/* Obtain a global statistic handle for ete delay-related statistics.	*/
				global_ete_shandle     = op_stat_reg ("ATM.AAL5 Delay (sec)",     OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				global_ete_var_shandle = op_stat_reg ("ATM.AAL5 Delay Variation", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
					
				/* Register local statistics. */
				ete_shandle     = op_stat_reg ("ATM.AAL5 Delay (sec)",     OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				ete_var_shandle = op_stat_reg ("ATM.AAL5 Delay Variation", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/* If required, initialize the global data collection ds.	*/
				if (ams_aal5_ete_data_init == OPC_TRUE)
					{
					ams_stat_data_init (&ams_aal5_ete_data_global);
					ams_aal5_ete_data_init = OPC_FALSE;
					}
				
				/* Initialize the local data collection ds. */
				ams_stat_data_init (&ams_aal5_ete_data_local);
				
				/* Trace statements. */
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Connection instantiated.", OPC_NIL);
					}
				
				/* Initially the segmentation buffer is empty. No segments need to be sent.	*/
				segment_send_scheduled = OPC_FALSE;
				
				/* Determine the field index value using which "payload type" information	*/
				/* will be set in the CPCS PDUs while waiting for segmentation (this is		*/
				/* required only when operating in the compound cell mode.)					*/
				if (compound_cell_mode_is_enabled == OPC_TRUE)
					{
					test_cpcs_pdu_pkptr = op_pk_create_fmt ("ams_aal5_cpcs_pdu");
					if (test_cpcs_pdu_pkptr == OPC_NIL)
						ams_aal5_error ("Unable to create AAL5 CPCS PDU packet.", OPC_NIL, OPC_NIL);
				
					/* Determine the field index at which additional information may be attached.	*/
					cpcs_pdu_PT_field_index = op_pk_fd_max_index (test_cpcs_pdu_pkptr) + 1;
					}
				else
					{
					/* Simple cell mode is used. The payload type information csn be set as the	*/
					/* first field of the "segmented" CPCS PDU packet.							*/
					cpcs_pdu_PT_field_index = 0;
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (setup) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "setup", "ams_aal5_conn_v3 [setup exit execs]")


			/** state (setup) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "setup", "data", "tr_8", "ams_aal5_conn_v3 [setup -> data : default / ]")
				/*---------------------------------------------------------*/



			/** state (data) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "data", state1_enter_exec, "ams_aal5_conn_v3 [data enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [data enter execs]", state1_enter_exec)
				{
				/* This state is branching point.  One of three */
				/* interrupts are expected:						*/
				/* 1. Data from the higher layer to be sent to	*/
				/*    the ATM module.							*/
				/* 2. Data from the ATM module to be sent to 	*/
				/*    the higher layer module.					*/
				/* 3. Call release notification from the SAAL.	*/
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_aal5_conn_v3")


			/** state (data) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "data", "ams_aal5_conn_v3 [data exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [data exit execs]", state1_exit_exec)
				{
				/* Access the argument memory pointer.			*/
				/* If this pointer is NIL, this is a standard	*/
				/* application or ATM stream interrupt.			*/
				/* Otherwise, the SAAL has invoked this			*/
				/* process with an SSCOP SDU and possibly a		*/
				/* release command.								*/
				aal_argmem_ptr = (AmsT_Aal_Current_Ev_Info*) op_pro_argmem_access ();
				if (aal_argmem_ptr != OPC_NIL)
					release = aal_argmem_ptr->release;
				else release = OPC_FALSE;
				
				/* Process incoming interrupts. Note that self interrupts	*/
				/* are scheduled to indicate "segmentation delay" intervals	*/
				/* so that, if available, the next ATM cell payload may be	*/
				/* dispatched to the ATM layer.								*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					intrpt_strm = op_intrpt_strm ();
				else
					intrpt_code = op_intrpt_code ();
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (data) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [data trans conditions]", state1_trans_conds)
			FSM_INIT_COND (FROM_ATM_DATA)
			FSM_TEST_COND (TO_ATM_DATA || SSCOP_PDU)
			FSM_TEST_COND (release)
			FSM_TEST_COND (PAYLOAD_SEND_TIMER)
			FSM_TEST_LOGIC ("data")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "FROM_ATM_DATA", "", "data", "fr_atm", "tr_4", "ams_aal5_conn_v3 [data -> fr_atm : FROM_ATM_DATA / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "TO_ATM_DATA || SSCOP_PDU", "", "data", "to_atm", "tr_6", "ams_aal5_conn_v3 [data -> to_atm : TO_ATM_DATA || SSCOP_PDU / ]")
				FSM_CASE_TRANSIT (2, 8, state8_enter_exec, ;, "release", "", "data", "release", "tr_22", "ams_aal5_conn_v3 [data -> release : release / ]")
				FSM_CASE_TRANSIT (3, 9, state9_enter_exec, ;, "PAYLOAD_SEND_TIMER", "", "data", "seg_send", "tr_91", "ams_aal5_conn_v3 [data -> seg_send : PAYLOAD_SEND_TIMER / ]")
				}
				/*---------------------------------------------------------*/



			/** state (to_atm) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "to_atm", state2_enter_exec, "ams_aal5_conn_v3 [to_atm enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [to_atm enter execs]", state2_enter_exec)
				{
				/* Data has arrived from the higher layer module.	*/
				/* The data is processed and sent to the ATM 		*/
				/* as cells.										*/
				
				/* Determine whether the SDU is from the SAAL or	*/
				/* from the application layer.						*/
				if (aal_argmem_ptr != OPC_NIL)
					{
					/* The SDU is from the SAAL.					*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, 
							"Received SSCOP PDU from SAAL.", "Encapsulating SDU in AAL5 CPCS PDU.", 
							"Segmenting AAL5 CPCS PDU and sending segments to ATM module.", OPC_NIL);
						}
				
					/* If this CPCS process does not yet know the 	*/
					/* process handle of SSCOP, store it now.		*/
					if (sscop_prohandle_stored == OPC_FALSE)
						{
						op_ici_attr_get (ptc_mem_ptr->aal_handle_iciptr, "sscop prohandle", &saal_prohandle_ptr);
						sscop_prohandle_stored = OPC_TRUE;
						}
				
					/* Mark the 'user_to_user' attribute with the	*/
					/* SSCOP SDU indication.						*/
					user_to_user = AMSC_AAL5_SSCOP_SDU;
				
					/* Set the payload type to be used in the interface ICI	*/
					/* passed to the ATM layer. The ATM layer will set the	*/
					/* payload type accordingly in the ATM cell.			*/ 
					payload_type = AMSC_ATM_PAYLOAD_TYPE_SIGNAL;
				
					/* Set the 'pkptr' to the packet passed in the	*/
					/* argument memory pointer.						*/
					pkptr = aal_argmem_ptr->intrpt_data;
					}
				else
					{
					/* The SDU is from the APL.						*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, 
							"Received APL PDU from APL.", "Encapsulating APL PDU in AAL5 CPCS PDU.", 
							"Segmenting AAL5 CPCS PDU and sending segments to ATM module.", OPC_NIL);
						}
				
					/* The 'user_to_user' indication should			*/
					/* indicate that this SDU is from the APL.		*/
					user_to_user = AMSC_AAL5_APL_SDU;
				
					/* Set the payload type to be used in the interface ICI	*/
					/* passed to the ATM layer. The ATM layer will set the	*/
					/* payload type accordingly in the ATM cell.			*/ 
					payload_type = AMSC_ATM_PAYLOAD_TYPE_DATA;
				
					/* Obtain the packet pointer.					*/
					pkptr = op_pk_get (op_intrpt_strm ());
					if (pkptr == OPC_NIL)
						ams_aal5_error ("Unable to get packet from input stream.", OPC_NIL, OPC_NIL);
				    }
				
				/* Encapsulate the packet in an ams_aal5_cpcs_pdu.	*/
				cpcs_pdu_ptr = ams_aal5_conn_cpcs_pdu_create (pkptr, user_to_user);
				
				/* Send the CPCS PDU to the ATM layer. */
				ams_aal5_conn_cpcs_pdu_send (cpcs_pdu_ptr, payload_type);
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (to_atm) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "to_atm", "ams_aal5_conn_v3 [to_atm exit execs]")


			/** state (to_atm) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "to_atm", "data", "tr_7", "ams_aal5_conn_v3 [to_atm -> data : default / ]")
				/*---------------------------------------------------------*/



			/** state (fr_atm) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "fr_atm", state3_enter_exec, "ams_aal5_conn_v3 [fr_atm enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [fr_atm enter execs]", state3_enter_exec)
				{
				/* Data has arrived from the ATM layer and may be ready to	*/
				/* be forwarded to the higher layer process. 				*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received DATA SEGMENT from ATM.", OPC_NIL);
					}
				
				/* Obtain the data segment.									*/
				pkptr = op_pk_get (op_intrpt_strm ());
				if (pkptr == OPC_NIL)
					ams_aal5_error ("Unable to get packet from input stream.", OPC_NIL, OPC_NIL);
				
				/* Insert the segment into the reassembly buffer.			*/
				op_sar_rsmbuf_seg_insert (reassembly_buffer, pkptr);
				
				/* Determine if a higher layer packet or packets were		*/
				/* completed.												*/
				while (op_sar_rsmbuf_pk_count (reassembly_buffer) > 0)
					{
					/* A PDU has been completed.							*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_minor ("AAL5 CPCS PDU Reassembled.", OPC_NIL);
						}
				
					/* Obtain the completed packet.							*/
					cpcs_pdu_ptr = op_sar_rsmbuf_pk_remove (reassembly_buffer);
					if (cpcs_pdu_ptr == OPC_NIL)
						ams_aal5_error ("Unable to get PDU packet from nonempty reassembly buffer.", OPC_NIL, OPC_NIL);
				
					/* De-encapsulate SDU.									*/
					if (op_pk_nfd_get (cpcs_pdu_ptr, "payload", &pkptr) == OPC_COMPCODE_FAILURE)
						ams_aal5_error ("Unable to get SDU payload from PDU packet.", OPC_NIL, OPC_NIL);		
				
					/* Get user_to_user indication.							*/
					/* This indication is to determine whether the SDU		*/
					/* is destined for the SAAL or the APL.					*/
					if (op_pk_nfd_get (cpcs_pdu_ptr, "UU", &user_to_user) == OPC_COMPCODE_FAILURE)
						ams_aal5_error ("Unable to get user-to-user indication from PDU packet.", OPC_NIL, OPC_NIL);
				
					/* Calculate end-to-end delay. 							*/
					ete_delay = op_sim_time () - op_pk_creation_time_get (cpcs_pdu_ptr);
				
					/* Destroy pdu.											*/
					op_pk_destroy (cpcs_pdu_ptr);
				
					/* Determine destination for the SDU.					*/
					if (user_to_user == AMSC_AAL5_SSCOP_SDU)
						{
						/* This SDU is an SSCOP SDU.						*/
						/* This SDU is destined for the SAAL.				*/
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_minor ("SSCOP PDU extracted from CPCS PDU.", 
								"Sending SSCOP PDU to SSCOP.", OPC_NIL);
							}
				
						/* Prepare the shared memory 						*/	
						sscop_iciptr = op_ici_create ("ams_sscop_ici");
						op_ici_attr_set (sscop_iciptr, "sscop pdu", pkptr);
						op_ici_attr_set (sscop_iciptr, "sscop prohandle", saal_prohandle_ptr);
						op_ici_install (sscop_iciptr);
						if (op_pro_valid (*saal_prohandle_ptr) != OPC_TRUE)
							{
							/* An SSCOP process has not been created yet	*/
							/* The root process will create and invoke a	*/
							/* new SSCOP process. This connection process 	*/
							/* should send a copy of the Par-child memory	*/
							/* so that the SSCOP is created for the correct	*/
							/* ATM connection.								*/
							op_ici_attr_set (sscop_iciptr, "ptc memptr",  ptc_mem_ptr);			
							}
				
						/* schedule an interrupt for the root process.		*/
						/* The root process will dispatch the data to SSCOP */
						op_intrpt_schedule_process (my_par_prohandle, 
													op_sim_time () + AMSC_AAL_REASS_DELAY, 
													AMSC_SAAL_SIGNAL);
						}
					else
						{
						/* This SDU is for the APL.							*/
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_minor ("APL PDU extracted from CPCS PDU.", 
								"Sending APL PDU to APL.", OPC_NIL);
							}
				
						/* Install application ici handle before sending apl the packet. */
						op_ici_install (ptc_mem_ptr->intf_iciptr);
				
						/* Update the statistics data. */
						ams_stat_sample_add (&ams_aal5_ete_data_global, ete_delay);
						ams_stat_sample_add (&ams_aal5_ete_data_local,  ete_delay);
				
						/* Write the statistics. */
						op_stat_write (global_ete_shandle, ete_delay);
						op_stat_write (global_ete_var_shandle, ams_stat_variance_obtain (&ams_aal5_ete_data_global));
						op_stat_write (ete_shandle, ete_delay);
						op_stat_write (ete_var_shandle, ams_stat_variance_obtain (&ams_aal5_ete_data_local));
				
						/* Send the completed packet to the higher layer. */
						op_pk_send_delayed (pkptr, to_apl_stream_index, AMSC_AAL_REASS_DELAY);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (fr_atm) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "fr_atm", "ams_aal5_conn_v3 [fr_atm exit execs]")


			/** state (fr_atm) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "fr_atm", "data", "tr_5", "ams_aal5_conn_v3 [fr_atm -> data : default / ]")
				/*---------------------------------------------------------*/



			/** state (end) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "end", state4_enter_exec, "ams_aal5_conn_v3 [end enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [end enter execs]", state4_enter_exec)
				{
				/* The higher level module has notified the AAL that 	*/
				/* that the call has ended.  This connection process	*/
				/* will destroy itself.									*/
				
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Connection terminated.", 
						"Destroying process.", OPC_NIL);
					}
				
				/* This process destroys itself, since					*/
				/* it is no longer required to handle the connection.	*/ 
				if (op_pro_destroy (my_prohandle) == OPC_COMPCODE_FAILURE)
					ams_aal5_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (end) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "end", "ams_aal5_conn_v3 [end exit execs]")


			/** state (end) transition processing **/
			FSM_TRANSIT_MISSING ("end")
				/*---------------------------------------------------------*/



			/** state (data_rel) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "data_rel", state5_enter_exec, "ams_aal5_conn_v3 [data_rel enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [data_rel enter execs]", state5_enter_exec)
				{
				/* The connection release procedure has			*/
				/* started.  No more APL data can be sent,		*/
				/* but ATM segments will still be accepted		*/
				/* until the SAAL releases this connection.		*/
				
				/* This state is branching point.  One of three */
				/* interrupts are expected:						*/
				/* 1. Data from the ATM module to be sent to 	*/
				/*    the higher layer module.					*/
				/* 2. Call end notification from the higher		*/
				/*    layer module.								*/
				 
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"ams_aal5_conn_v3")


			/** state (data_rel) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "data_rel", "ams_aal5_conn_v3 [data_rel exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [data_rel exit execs]", state5_exit_exec)
				{
				/* Access the argument memory pointer.			*/
				/* If this pointer is NIL, this is a standard	*/
				/* application or ATM stream interrupt.			*/
				/* Otherwise, the SAAL has invoked this			*/
				/* process with a release command.				*/
				aal_argmem_ptr = (AmsT_Aal_Current_Ev_Info*) op_pro_argmem_access ();
				if (aal_argmem_ptr != OPC_NIL)
					release = aal_argmem_ptr->release;
				else release = OPC_FALSE;
				
				/* Process incoming interrupts. Note that self interrupts	*/
				/* are scheduled to indicate "segmentation delay" intervals	*/
				/* so that, if available, the next ATM cell payload may be	*/
				/* dispatched to the ATM layer.								*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					intrpt_strm = op_intrpt_strm ();
				else
					intrpt_code = op_intrpt_code ();
				
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (data_rel) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [data_rel trans conditions]", state5_trans_conds)
			FSM_INIT_COND (release)
			FSM_TEST_COND (FROM_ATM_DATA)
			FSM_TEST_COND (TO_ATM_DATA)
			FSM_TEST_COND (PAYLOAD_SEND_TIMER)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("data_rel")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "release", "", "data_rel", "end", "tr_9", "ams_aal5_conn_v3 [data_rel -> end : release / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "FROM_ATM_DATA", "", "data_rel", "fr_atm_rel", "tr_4", "ams_aal5_conn_v3 [data_rel -> fr_atm_rel : FROM_ATM_DATA / ]")
				FSM_CASE_TRANSIT (2, 6, state6_enter_exec, ;, "TO_ATM_DATA", "", "data_rel", "to_atm_rel", "tr_6", "ams_aal5_conn_v3 [data_rel -> to_atm_rel : TO_ATM_DATA / ]")
				FSM_CASE_TRANSIT (3, 10, state10_enter_exec, ;, "PAYLOAD_SEND_TIMER", "", "data_rel", "seg_send_rel", "tr_97", "ams_aal5_conn_v3 [data_rel -> seg_send_rel : PAYLOAD_SEND_TIMER / ]")
				FSM_CASE_TRANSIT (4, 8, state8_enter_exec, ;, "default", "", "data_rel", "release", "tr_24", "ams_aal5_conn_v3 [data_rel -> release : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (to_atm_rel) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "to_atm_rel", state6_enter_exec, "ams_aal5_conn_v3 [to_atm_rel enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [to_atm_rel enter execs]", state6_enter_exec)
				{
				/* Data has arrived from the higher layer module.	*/
				/* Do not accept this data, as a release has been	*/
				/* indicated or requested.							*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, 
						"Received DATA from APL after END.  Destroying packet.", OPC_NIL);
					}
				
				/* Obtain the packet pointer. 						*/
				pkptr = op_pk_get (op_intrpt_strm ());
				
				/* Destroy the packet. 								*/
				if (pkptr != OPC_NIL)
					op_pk_destroy (pkptr);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (to_atm_rel) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "to_atm_rel", "ams_aal5_conn_v3 [to_atm_rel exit execs]")


			/** state (to_atm_rel) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "to_atm_rel", "data_rel", "tr_7", "ams_aal5_conn_v3 [to_atm_rel -> data_rel : default / ]")
				/*---------------------------------------------------------*/



			/** state (fr_atm_rel) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "fr_atm_rel", state7_enter_exec, "ams_aal5_conn_v3 [fr_atm_rel enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [fr_atm_rel enter execs]", state7_enter_exec)
				{
				/* Data has arrived from the ATM layer and may be ready to	*/
				/* be forwarded to the higher layer process. 				*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received DATA SEGMENT from ATM.", OPC_NIL);
					}
				
				/* Obtain the data segment. */
				pkptr = op_pk_get (op_intrpt_strm ());
				if (pkptr == OPC_NIL)
					ams_aal5_error ("Unable to get packet from input stream.", OPC_NIL, OPC_NIL);
				
				/* Insert the segment into the reassembly buffer.			*/
				op_sar_rsmbuf_seg_insert (reassembly_buffer, pkptr);
				
				/* Determine if a higher layer packet or packets were		*/
				/* completed.												*/
				while (op_sar_rsmbuf_pk_count (reassembly_buffer) > 0)
					{
					/* An SDU has been completed.							*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_minor ("AAL5 CPCS PDU Reassembled.", OPC_NIL);
						}
				
					/* Obtain the completed packet.							*/
					cpcs_pdu_ptr = op_sar_rsmbuf_pk_remove (reassembly_buffer);
					if (cpcs_pdu_ptr == OPC_NIL)
						ams_aal5_error ("Unable to get PDU packet from nonempty reassembly buffer.", OPC_NIL, OPC_NIL);
				
					/* De-encapsulate SDU.									*/
					if (op_pk_nfd_get (cpcs_pdu_ptr, "payload", &pkptr) == OPC_COMPCODE_FAILURE)
						ams_aal5_error ("Unable to get SDU payload from PDU packet.", OPC_NIL, OPC_NIL);
				
					/* Get user_to_user indication.							*/
					if (op_pk_nfd_get (cpcs_pdu_ptr, "UU", &user_to_user) == OPC_COMPCODE_FAILURE)
						ams_aal5_error ("Unable to get user-to-user indication from PDU packet.", OPC_NIL, OPC_NIL);
				
					/* Destroy the PDU.										*/
					op_pk_destroy (cpcs_pdu_ptr);
				
					/* Determine destination for the SDU.					*/
					if (user_to_user == AMSC_AAL5_SSCOP_SDU)
						{
						/* This is an SSCOP SDU.							*/
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_minor ("SSCOP PDU extracted from CPCS PDU.", 
								"Sending SSCOP PDU to SAAL.", OPC_NIL);
							}
				
						/* Create an SAAL ICI.  This ICI will be associated	*/
						/* with an AMSC_SAAL_SIGNAL for the SAAL.			*/
						sscop_iciptr = op_ici_create ("ams_saal_ici");
						if (sscop_iciptr == OPC_NIL)
							ams_aal5_error ("Unable to create SAAL ICI.", OPC_NIL, OPC_NIL);
				
						/* Set the SAAL prohandle.  This allows the			*/
						/* ams_aal_disp process to route the signal to the	*/
						/* proper SAAL.										*/
						if (op_ici_attr_set (sscop_iciptr, "saal prohandle", saal_prohandle_ptr) == OPC_COMPCODE_FAILURE)
							ams_aal5_error ("Unable to set SAAL process handle in ICI.", OPC_NIL, OPC_NIL);
				
						/* Set the 'signal packet' attribute to the pointer	*/
						/* to the SSCOP PDU packet.							*/
						if (op_ici_attr_set (sscop_iciptr, "signal packet", pkptr) == OPC_COMPCODE_FAILURE)
							ams_aal5_error ("Unable to set signal packet in SAAL ICI.", OPC_NIL, OPC_NIL);
						op_ici_install (sscop_iciptr);
				
						/* Schedule the interrupt for the SAAL.				*/
						evh = op_intrpt_schedule_remote (op_sim_time () + AMSC_AAL_REASS_DELAY, AMSC_SAAL_SIGNAL, op_id_self ());
						if (op_ev_valid (evh) == OPC_FALSE)
							ams_aal5_error ("Unable to schedule remote interrupt for SAAL.", OPC_NIL, OPC_NIL);
						}
					else
						{
						/* This is an APL PDU.								*/
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_minor ("APL PDU extracted from CPCS PDU.", 
								"Sending APL PDU to APL.", OPC_NIL);
							}
				
						/* Install application ici handle before sending apl the packet. */
						op_ici_install (ptc_mem_ptr->apl_handle_iciptr);
				
						/* Send the completed packet to the higher layer. */
						op_pk_send_delayed (pkptr, to_apl_stream_index, AMSC_AAL_REASS_DELAY);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (fr_atm_rel) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "fr_atm_rel", "ams_aal5_conn_v3 [fr_atm_rel exit execs]")


			/** state (fr_atm_rel) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "fr_atm_rel", "data_rel", "tr_5", "ams_aal5_conn_v3 [fr_atm_rel -> data_rel : default / ]")
				/*---------------------------------------------------------*/



			/** state (release) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "release", state8_enter_exec, "ams_aal5_conn_v3 [release enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [release enter execs]", state8_enter_exec)
				{
				/* Data has arrived from the higher layer module.	*/
				/* The data is processed and sent to the ATM 		*/
				/* as cells.										*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, 
						"Received SSCOP PDU from SAAL.", "Encapsulating SDU in AAL5 CPCS PDU.", 
						"Segmenting AAL5 CPCS PDU and sending segments to ATM module.",
						"Transitioning to data_END state.", OPC_NIL);
					}
				
				/* Set the AAL connection process handle in the		*/
				/* control information being passed to ATM.  This	*/
				/* will be used by the ATM layer model to check		*/
				/* validity of the connection process before		*/
				/* processign incoming cell payloads.				*/
				if (op_ici_attr_set (ptc_mem_ptr->atm_handle_iciptr, "AAL prohandle", &my_prohandle) == OPC_COMPCODE_FAILURE)
					{
				    ams_aal5_error ("Could not set AAL process handle.", OPC_NIL, OPC_NIL);
					}
				
				/* Set the payload type in the interface ICI	*/
				/* passed to the ATM layer. The ATM layer will  */
				/* set the payload type accordingly in the ATM  */
				/* cell.										*/ 
				if (op_ici_attr_set (ptc_mem_ptr->atm_handle_iciptr, "Payload Type", AMSC_ATM_PAYLOAD_TYPE_SIGNAL) == OPC_COMPCODE_FAILURE)
					{
				    ams_aal5_error ("Could not set Payload Type in the interface ICI.", OPC_NIL, OPC_NIL);
					}
				
				/* Install the handle iciptr to the ATM before		*/
				/* sending the data segments.						*/
				op_ici_install (ptc_mem_ptr->atm_handle_iciptr);
				
				/* Encapsulate the packet in an ams_aal5_cpcs_pdu.	*/
				cpcs_pdu_ptr = ams_aal5_conn_cpcs_pdu_create ((aal_argmem_ptr->intrpt_data), AMSC_AAL5_SSCOP_SDU);
				
				/* Send the cpcs pdu to the ATM layer. 	*/
				ams_aal5_conn_cpcs_pdu_send (cpcs_pdu_ptr, AMSC_ATM_PAYLOAD_TYPE_SIGNAL);
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (release) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "release", "ams_aal5_conn_v3 [release exit execs]")


			/** state (release) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "release", "data_rel", "tr_23", "ams_aal5_conn_v3 [release -> data_rel : default / ]")
				/*---------------------------------------------------------*/



			/** state (seg_send) enter executives **/
			FSM_STATE_ENTER_FORCED (9, "seg_send", state9_enter_exec, "ams_aal5_conn_v3 [seg_send enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [seg_send enter execs]", state9_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received segment timer interrupt.", OPC_NIL);
					}
				
				/* Send the new ATM payload segment that is ready to be sent.	*/
				ams_aal5_conn_send_atm_payload ();
				
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** state (seg_send) exit executives **/
			FSM_STATE_EXIT_FORCED (9, "seg_send", "ams_aal5_conn_v3 [seg_send exit execs]")


			/** state (seg_send) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "seg_send", "data", "tr_93", "ams_aal5_conn_v3 [seg_send -> data : default / ]")
				/*---------------------------------------------------------*/



			/** state (seg_send_rel) enter executives **/
			FSM_STATE_ENTER_FORCED (10, "seg_send_rel", state10_enter_exec, "ams_aal5_conn_v3 [seg_send_rel enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [seg_send_rel enter execs]", state10_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received segment timer interrupt.", OPC_NIL);
					}
				
				/* Send the new ATM payload segment that is ready to be sent.	*/
				ams_aal5_conn_send_atm_payload ();
				
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** state (seg_send_rel) exit executives **/
			FSM_STATE_EXIT_FORCED (10, "seg_send_rel", "ams_aal5_conn_v3 [seg_send_rel exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal5_conn_v3 [seg_send_rel exit execs]", state10_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state10_exit_exec)


			/** state (seg_send_rel) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "seg_send_rel", "data_rel", "tr_95", "ams_aal5_conn_v3 [seg_send_rel -> data_rel : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_aal5_conn_v3")
		}
	}




void
_op_ams_aal5_conn_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_aal5_conn_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Display connection process information.		*/
		printf ("\n AAL 5 connection process details:\n");
		printf (" ---------------------------------\n");
		printf (" AAL Module ID:            %d\n", op_id_self ());
		printf (" Connection Process ID:    %d\n", my_pro_id);
		if (saal_prohandle_ptr != OPC_NIL)
			printf (" Signaling AAL Process ID: %d\n", op_pro_id (*saal_prohandle_ptr));
		
		/* Display neighbor information, if requested.	*/
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print information.						*/
			ams_neighbor_data_print (nbr_data_ptr, ams_neighbor_desc_print_noop);
			}	
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_aal5_conn_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__;
#endif

	FIN_MT (_op_ams_aal5_conn_v3_terminate ())

	if (1)
		{

		/* Termination Block */

		BINIT
		{
		/* destroying the buffer created at setup */
		op_sar_buf_destroy (segmentation_buffer);
		op_sar_buf_destroy (reassembly_buffer);
		
		/* Destroy the list with its contents used to store */
		/* CPCS PDUs.										*/
		op_prg_list_free (cpcs_pdu_list_ptr);
		op_prg_mem_free (cpcs_pdu_list_ptr);
		
		/* Release the ptc memory	*/
		op_prg_mem_free (ptc_mem_ptr->connection_info_ptr);
		op_prg_mem_free (ptc_mem_ptr);
		
		/* Cancel pending events	*/
		if (op_ev_valid (segment_send_evh) && op_ev_pending (segment_send_evh))
			op_ev_cancel (segment_send_evh);
		}

		/* End of Termination Block */

		}
	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_aal5_conn_v3_svar function. */
#undef my_prohandle
#undef my_par_prohandle
#undef my_pro_id
#undef ptc_mem_ptr
#undef module_data_ptr
#undef atm_connection_handle
#undef to_apl_stream_index
#undef from_apl_stream_index
#undef pid_string
#undef debug_mode
#undef segmentation_buffer
#undef reassembly_buffer
#undef nbr_data_ptr
#undef segmentation_time
#undef saal_prohandle_ptr
#undef sscop_prohandle_stored
#undef seg_delay
#undef compound_cell_mode_is_enabled
#undef ams_aal5_ete_data_local
#undef global_ete_shandle
#undef global_ete_var_shandle
#undef ete_shandle
#undef ete_var_shandle
#undef segment_send_scheduled
#undef segment_send_evh
#undef cpcs_pdu_list_ptr
#undef cpcs_pdu_list_size
#undef cpcs_pdu_PT_field_index

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_aal5_conn_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_aal5_conn_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_aal5_conn_v3)",
		sizeof (ams_aal5_conn_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_aal5_conn_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_aal5_conn_v3_state * ptr;
	FIN_MT (_op_ams_aal5_conn_v3_alloc (obtype))

	ptr = (ams_aal5_conn_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_aal5_conn_v3 [setup enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_aal5_conn_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_aal5_conn_v3_state		*prs_ptr;

	FIN_MT (_op_ams_aal5_conn_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_aal5_conn_v3_state *)gen_ptr;

	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("my_par_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_par_prohandle);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("ptc_mem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ptc_mem_ptr);
		FOUT
		}
	if (strcmp ("module_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->module_data_ptr);
		FOUT
		}
	if (strcmp ("atm_connection_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_connection_handle);
		FOUT
		}
	if (strcmp ("to_apl_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_apl_stream_index);
		FOUT
		}
	if (strcmp ("from_apl_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_apl_stream_index);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("segmentation_buffer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->segmentation_buffer);
		FOUT
		}
	if (strcmp ("reassembly_buffer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reassembly_buffer);
		FOUT
		}
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
		FOUT
		}
	if (strcmp ("segmentation_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->segmentation_time);
		FOUT
		}
	if (strcmp ("saal_prohandle_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->saal_prohandle_ptr);
		FOUT
		}
	if (strcmp ("sscop_prohandle_stored" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sscop_prohandle_stored);
		FOUT
		}
	if (strcmp ("seg_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->seg_delay);
		FOUT
		}
	if (strcmp ("compound_cell_mode_is_enabled" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->compound_cell_mode_is_enabled);
		FOUT
		}
	if (strcmp ("ams_aal5_ete_data_local" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ams_aal5_ete_data_local);
		FOUT
		}
	if (strcmp ("global_ete_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ete_shandle);
		FOUT
		}
	if (strcmp ("global_ete_var_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ete_var_shandle);
		FOUT
		}
	if (strcmp ("ete_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_shandle);
		FOUT
		}
	if (strcmp ("ete_var_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_var_shandle);
		FOUT
		}
	if (strcmp ("segment_send_scheduled" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->segment_send_scheduled);
		FOUT
		}
	if (strcmp ("segment_send_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->segment_send_evh);
		FOUT
		}
	if (strcmp ("cpcs_pdu_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cpcs_pdu_list_ptr);
		FOUT
		}
	if (strcmp ("cpcs_pdu_list_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cpcs_pdu_list_size);
		FOUT
		}
	if (strcmp ("cpcs_pdu_PT_field_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cpcs_pdu_PT_field_index);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

