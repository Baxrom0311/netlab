/* PROVENANCE: the reference's own process model ethcoax/eth_mac_v2.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m eth_mac_v2 -mod_dirs C:\Users\Docker\nlgen_pr
 * (70754 bytes, 1953 lines as generated; sha256 6a0ac4df1708578115d1be0195794c2ca300b392c806028b98e5e38e5d5876c6).
 * The installation ships this model as a .pr.m only. Manifest row: model `eth_mac_v2` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: eth_mac_v2.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char eth_mac_v2_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA2D 6B2AFA2D 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Includes. */
#include <oms_pr.h>
#include <oms_tan.h>
#include <oms_auto_addr_support.h>

/* Incoming statistics wires */
#define DEFERENCE_INSTAT			0
#define COLLISION_DETECT_INSTAT		1
#define TRANSMITTING_INSTAT			2

/* Outgoing statistics wires */
#define FRAME_WAITING_OUTSTAT		0

/* Incoming packet streams */
#define LOW_LAYER_INPUT_STREAM		0
#define HIGH_LAYER_INPUT_STREAM		1

/* Outgoing packet streams */
#define LOW_LAYER_OUTPUT_STREAM		0
#define HIGH_LAYER_OUTPUT_STREAM	1


/*** Ethernet constants ***/

/* Maximum number of transmission attempts for a given frame */
#define ATTEMPT_LIMIT				16

/* Truncation point for exponential backoff algorithm */
#define BACKOFF_LIMIT				10

/* Slot time is the quantum for backoff interval computation.	*/
/* It is a function of the data transmission rate, which is		*/
/* obtained directly from the attr. list of the transmitter.	*/ 
#define SLOT_TIME					(512 / bit_rate)

/* Constants used for controlling the frame size */
#define MIN_DATA_SIZE				368
#define MAX_DATA_SIZE				12000
#define MIN_FRAME_SIZE				512
#define PREAMBLE_SIZE				64

/* Length of segment (in bits) that is sent after collision detection */
#define JAM_SIZE					32

/* Wild-carding ethernet address which represents any destination */
#define ETH_MAC_BROADCAST_ADDR		-1

/*** Transmit completion status codes ***/
#define STATUS_ERR_LATE_COLL      	0
#define STATUS_ERR_EXCESS_COLL     	1
#define STATUS_OK					2
#define STATUS_RETRANSMIT_PENDING	3

/*** Mnemonic macros for transitions and executives ***/
#define DEFERENCE_ON		(op_stat_local_read (DEFERENCE_INSTAT) == 1.0)
#define DEFERENCE_OFF		(op_stat_local_read (DEFERENCE_INSTAT) == 0.0)

#define DEFERENCE_LOW		(op_intrpt_type () == OPC_INTRPT_STAT &&  		\
							 op_intrpt_stat () == DEFERENCE_INSTAT && 		\
							 DEFERENCE_OFF)

#define COLL_DET_HIGH      	(op_intrpt_type () == OPC_INTRPT_STAT &&  		\
							 op_intrpt_stat () == COLLISION_DETECT_INSTAT &&\
							 op_stat_local_read (COLLISION_DETECT_INSTAT) == 1.0)

#define XMITTING_LOW		(op_intrpt_type () == OPC_INTRPT_STAT &&		\
							 op_intrpt_stat () == TRANSMITTING_INSTAT && 	\
							 op_stat_local_read (TRANSMITTING_INSTAT) == 0.0)

#define FRAME_ARRIVAL		(intrpt_type == OPC_INTRPT_STRM &&		\
							 (intrpt_strm == HIGH_LAYER_INPUT_STREAM || \
							  intrpt_strm == strm_from_ip            || \
							  intrpt_strm == strm_from_ipx))

#define EXCESS_COL			(tx_comp_status == STATUS_ERR_EXCESS_COLL)
#define LATE_COL			(tx_comp_status == STATUS_ERR_LATE_COLL)

#define JAM_END				(op_intrpt_type () == OPC_INTRPT_SELF)
#define BACKOFF_END			(op_intrpt_type () == OPC_INTRPT_SELF)

#define SET_FRM_WAIT		{frame_waiting = 1;                       		\
							 op_stat_write (frame_handle, 1.0);}	

#define QUEUE_EMPTY			(op_q_stat (OPC_QSTAT_PKSIZE) == 0.0)

#define SET_ENTRY			reentry = 0;
#define SET_REENTRY			reentry = 1;

/* Function declarations. */
static void		eth_mac_phys_layer_ignore ();
static void		eth_mac_phys_layer_listen ();
static void		eth_mac_phys_pk_accept ();
static void		eth_mac_llc_pk_accept ();
static void		eth_mac_error (const char* ,const char* ,const char* );
static void		eth_mac_warn (const char* ,const char* ,const char* );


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
	int	                    		frame_waiting                                   ;
	int	                    		attempts                                        ;
	int	                    		tx_comp_status                                  ;
	int	                    		max_backoff                                     ;
	Packet*	                		current_frame                                   ;
	Packet*	                		arriv_frame                                     ;
	double	                 		frame_start_time                                ;
	Ici*	                   		llc_iciptr                                      ;
	Objid	                  		tx_objid                                        ;
	Objid	                  		tx_channel_objid                                ;
	OpT_Int64	              		my_address                                      ;
	Objid	                  		my_objid                                        ;
	double	                 		bit_rate                                        ;
	double	                 		frag_time                                       ;
	int	                    		reentry                                         ;
	int	                    		promis                                          ;
	Boolean	                		mac_port_of_a_bridge_switch_node                ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;
	Objid	                  		own_node_objid                                  ;
	Prohandle	              		own_prohandle                                   ;
	char	                   		proc_model_name[20]                             ;
	Stathandle	             		frame_handle                                    ;
	Stathandle	             		packet_load_handle                              ;
	Stathandle	             		bit_load_handle                                 ;
	Stathandle	             		packet_sec_load_handle                          ;
	Stathandle	             		bit_sec_load_handle                             ;
	Stathandle	             		collision_num_handle                            ;
	Stathandle	             		packet_thru_handle                              ;
	Stathandle	             		bit_thru_handle                                 ;
	Stathandle	             		packet_sec_thru_handle                          ;
	Stathandle	             		bit_sec_thru_handle                             ;
	Stathandle	             		ete_handle                                      ;
	Stathandle	             		global_ete_handle                               ;
	Stathandle	             		retrans_handle                                  ;
	double	                 		eth_mac_global_ete_delay                        ;
	int	                    		strm_to_ip                                      ;	/* * State variables used in multiplexing packets from and to IP and IPX.*  */
	int	                    		strm_from_ip                                    ;
	int	                    		strm_to_ipx                                     ;
	int	                    		strm_from_ipx                                   ;
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Auto-address assignment handle. Used while       */
	                        		                                                	/* auto-address and destination address selection.  */
	Objid	                  		mac_comp_objid                                  ;	/* A compound variable to store all ethcoax mac parameters  */
	                        		                                                	/* pertaining to one ethcoax interface                      */
	Objid	                  		mac_attr_objid                                  ;	/* The objid that corresponds to ethcoax mac parameters  */
	} eth_mac_v2_state;

#define frame_waiting           		op_sv_ptr->frame_waiting
#define attempts                		op_sv_ptr->attempts
#define tx_comp_status          		op_sv_ptr->tx_comp_status
#define max_backoff             		op_sv_ptr->max_backoff
#define current_frame           		op_sv_ptr->current_frame
#define arriv_frame             		op_sv_ptr->arriv_frame
#define frame_start_time        		op_sv_ptr->frame_start_time
#define llc_iciptr              		op_sv_ptr->llc_iciptr
#define tx_objid                		op_sv_ptr->tx_objid
#define tx_channel_objid        		op_sv_ptr->tx_channel_objid
#define my_address              		op_sv_ptr->my_address
#define my_objid                		op_sv_ptr->my_objid
#define bit_rate                		op_sv_ptr->bit_rate
#define frag_time               		op_sv_ptr->frag_time
#define reentry                 		op_sv_ptr->reentry
#define promis                  		op_sv_ptr->promis
#define mac_port_of_a_bridge_switch_node		op_sv_ptr->mac_port_of_a_bridge_switch_node
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define own_node_objid          		op_sv_ptr->own_node_objid
#define own_prohandle           		op_sv_ptr->own_prohandle
#define proc_model_name         		op_sv_ptr->proc_model_name
#define frame_handle            		op_sv_ptr->frame_handle
#define packet_load_handle      		op_sv_ptr->packet_load_handle
#define bit_load_handle         		op_sv_ptr->bit_load_handle
#define packet_sec_load_handle  		op_sv_ptr->packet_sec_load_handle
#define bit_sec_load_handle     		op_sv_ptr->bit_sec_load_handle
#define collision_num_handle    		op_sv_ptr->collision_num_handle
#define packet_thru_handle      		op_sv_ptr->packet_thru_handle
#define bit_thru_handle         		op_sv_ptr->bit_thru_handle
#define packet_sec_thru_handle  		op_sv_ptr->packet_sec_thru_handle
#define bit_sec_thru_handle     		op_sv_ptr->bit_sec_thru_handle
#define ete_handle              		op_sv_ptr->ete_handle
#define global_ete_handle       		op_sv_ptr->global_ete_handle
#define retrans_handle          		op_sv_ptr->retrans_handle
#define eth_mac_global_ete_delay		op_sv_ptr->eth_mac_global_ete_delay
#define strm_to_ip              		op_sv_ptr->strm_to_ip
#define strm_from_ip            		op_sv_ptr->strm_from_ip
#define strm_to_ipx             		op_sv_ptr->strm_to_ipx
#define strm_from_ipx           		op_sv_ptr->strm_from_ipx
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle
#define mac_comp_objid          		op_sv_ptr->mac_comp_objid
#define mac_attr_objid          		op_sv_ptr->mac_attr_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	eth_mac_v2_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((eth_mac_v2_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
eth_mac_phys_layer_ignore ()
	{
	/** Disable reception of physical layer events. **/
	FIN (eth_mac_phys_layer_ignore ());

	op_intrpt_disable (OPC_INTRPT_STAT, DEFERENCE_INSTAT, OPC_FALSE);
	op_intrpt_disable (OPC_INTRPT_STAT, COLLISION_DETECT_INSTAT, OPC_FALSE);
	op_intrpt_disable (OPC_INTRPT_STAT, TRANSMITTING_INSTAT, OPC_FALSE);

	FOUT;
	}


static void
eth_mac_phys_layer_listen ()
	{
	/** Disable reception of physical layer events. **/
	FIN (eth_mac_phys_layer_listen ());

	op_intrpt_enable (OPC_INTRPT_STAT, DEFERENCE_INSTAT);
	op_intrpt_enable (OPC_INTRPT_STAT, COLLISION_DETECT_INSTAT);
	op_intrpt_enable (OPC_INTRPT_STAT, TRANSMITTING_INSTAT);

	FOUT;
	}


static void
eth_mac_phys_pk_accept ()
	{
	Packet*			eth_pkptr;
	Packet*			llc_pkptr;
	OpT_Int64		dest_addr, src_addr;
	int				protocol_type;
	double			ete_delay;
	int				mac_id;
	Boolean			accept = OPC_FALSE;
    double          pk_size;

	/** Accept a packet arriving from the physical layer. **/
	FIN (eth_mac_phys_pk_accept ())

	/* Acquire the ethernet frame. */
	eth_pkptr = op_pk_get (LOW_LAYER_INPUT_STREAM);
	if (eth_pkptr == OPC_NIL)
		{
		eth_mac_error ("Unable to get frame from physical layer.", OPC_NIL, OPC_NIL);
		}

	/* Extract the destination address from the frame. */
	if (op_pk_nfd_get_int64 (eth_pkptr, "dst_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to get destination address from incoming frame.",
			OPC_NIL, OPC_NIL);
		}

	/* Determine whether or not to accept the packet and send it	*/
	/* up to the higher layers.										*/
	/* If the destination address is my address, accept.			*/
	if (dest_addr == my_address)
		accept = OPC_TRUE;

	/* Get the ID of the MAC that last sent the packet 				*/
	/* If this corrosponds to my own object ID, discard the packet	*/
	op_pk_nfd_get (eth_pkptr, "last_sent_MAC_ID", &mac_id);

	/* If in promiscuous mode and this packet was not sent by this	*/
	/* MAC, accept.													*/
	if ((promis == 1) && (mac_id != op_id_self ()))
		accept = OPC_TRUE;

	/* If the packet is a broadcast packet and the packet was not	*/
	/* sent by this MAC, accept.									*/
	if ((dest_addr == ETH_MAC_BROADCAST_ADDR) && (mac_id != op_id_self ()))
		accept = OPC_TRUE;

	/* If this packet is unacceptable, destroy it and exit.			*/
	if (!accept)
		{
		op_pk_destroy (eth_pkptr);
		FOUT;
		}

	/* The frame is accepted; decapsulate the data contents */
	op_pk_nfd_get (eth_pkptr, "data", &llc_pkptr);
	if (llc_pkptr == OPC_NIL)
		{
		eth_mac_error ("Received frame with NIL data field.", OPC_NIL, OPC_NIL);
		}

	/* Set the contents of the LLC-destined ICI. */
	/* Set the address of the transmitting station. */
	if (op_pk_nfd_get_int64 (eth_pkptr, "src_addr", &src_addr) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to get source address from incoming frame.", OPC_NIL, OPC_NIL);
		}
	if (op_ici_attr_set_int64 (llc_iciptr, "src_addr", src_addr) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to set source address in LLC ICI.",
			OPC_NIL, OPC_NIL);
		}

	/* Set the destination address: this mainly serves	*/
	/* to distinguish packets received under broadcast.	*/
	if (op_ici_attr_set_int64 (llc_iciptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to set destination address in LLC ICI.",
			OPC_NIL, OPC_NIL);
		}

	/* Set the protocol type. */
	if (op_pk_nfd_get (eth_pkptr, "type", &protocol_type) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to get protocol type from incoming frame.",
			OPC_NIL, OPC_NIL);
		}
	if (op_ici_attr_set (llc_iciptr, "protocol_type", protocol_type)
		== OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to set protocol type in LLC ICI.",
			OPC_NIL, OPC_NIL);
		}

	/* Forward the data packet and the ICI to the higher layer. */
	op_ici_install (llc_iciptr);

	/* Calculate Statistics. In the model code (below), we      */
	/* will record the "<units>/sec" statistic in <units>		*/
	/* where <units> can be "bits" or "packets". OPNET's 		*/
	/* statistics "capture mode" feature will be used to		*/
	/* record it in <units>/sec.								*/

	op_stat_write(packet_thru_handle,     1.0);
	op_stat_write(packet_sec_thru_handle, 1.0);

	pk_size = (double) op_pk_total_size_get(llc_pkptr);
	op_stat_write(bit_thru_handle,     pk_size);
	op_stat_write(bit_sec_thru_handle, pk_size);
	
	/* Record extra data-points to enable proper computation of	*/
	/* of the "sum/time" based statistics.						*/
	op_stat_write(bit_sec_thru_handle,    0.0);
	op_stat_write(packet_sec_thru_handle, 0.0);

	/* Compute/record ethernet end-to-end delay statistic */  
	ete_delay = (op_sim_time() - op_pk_stamp_time_get(eth_pkptr));
	eth_mac_global_ete_delay = ete_delay;

	op_stat_write (ete_handle, ete_delay);
	op_stat_write (global_ete_handle, eth_mac_global_ete_delay);

	/* Check the value obtained from the 'type' field of the packet.	*/
	/* Two values defined. A value of 0x800 indicates that the packet	*/
	/* should be sent to the IP network layer, and a value of 0x900		*/
	/* indicates that the packet should be sent to the IPX network		*/
	/* layer. Depending on the result of the check on the 'type' field	*/
	/* the corresponding output stream index is checked to see if this	*/
	/* module has discovered a neighbor that accepts packets of this	*/
	/* 'type'.															*/
	if ((protocol_type == 0x800) && (strm_to_ip != OPC_INT_UNDEF))
		{
		op_pk_send (llc_pkptr, strm_to_ip);
		}
	else if ((protocol_type == 0x900) && (strm_to_ipx != OPC_INT_UNDEF))
		{
		op_pk_send (llc_pkptr, strm_to_ipx);
		}
	else
		{
		op_pk_send (llc_pkptr, HIGH_LAYER_OUTPUT_STREAM);
		}

	/* The Ethernet frame is no longer needed; destroy it. */
	op_pk_destroy (eth_pkptr); 

	FOUT;
	}


static void
eth_mac_llc_pk_accept ()
	{
	Packet*			llc_pkptr;
	Packet*			eth_pkptr;
	Ici*			iciptr;
	OpT_Int64		dest_addr, src_addr;
	int				protocol_type;
	char			error_string [512];
    double 			pk_size;
	
	
	/** Accept an arriving packet from the higher layer (LLC). **/
	FIN (eth_mac_llc_pk_accept ())

	/* Acquire the packet. */
	llc_pkptr = op_pk_get (op_intrpt_strm ());
	pk_size   = (double) op_pk_total_size_get(llc_pkptr);

	if (llc_pkptr == OPC_NIL)
		{
		eth_mac_error ("No packet available from LLC.", OPC_NIL, OPC_NIL);
		}

	/* LLC data larger than the maximum acceptable size is	*/
	/* an error: print a warning and discard the packet.	*/
	if (pk_size > MAX_DATA_SIZE)
		{
		/* Compose and display the error message. */
		sprintf (error_string, "Packet with " OPC_PACKET_SIZE_FMT " bits received; maximum size is %d.",
			op_pk_total_size_get (llc_pkptr), MAX_DATA_SIZE);
		eth_mac_warn (error_string, "Discarding invalid packet.", OPC_NIL);
     	
		/* Throw away the packet and return. */
		op_pk_destroy (llc_pkptr);
	
		FOUT;	
		}

	/* Get the ICI associated with this MAC invocation. */
	iciptr = op_intrpt_ici ();
	if (iciptr == OPC_NIL)
		{
		eth_mac_error ("No ICI was received with data from LLC.", OPC_NIL, OPC_NIL);
		}

	/* From the ICI, obtain the intended destination address. */
	if (op_ici_attr_get_int64 (iciptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to get destination address for outgoing frame.",
			OPC_NIL, OPC_NIL);
		}
	
	/* Create an Ethernet frame in which to encapsulate the LLC data. */
	eth_pkptr = op_pk_create_fmt ("ethernet");
	if (eth_pkptr == OPC_NIL)
		{
		eth_mac_error ("Unable to create Ethernet frame for encapsulation.",
			OPC_NIL, OPC_NIL);
		}

	/* Stamp the packet. */
	op_pk_stamp (eth_pkptr);

	/* Calculate Statistics. In the model code (below), we		*/
	/* will record the "<units>/sec" statistic in <units>		*/
	/* where <units> can be "bits" or "packets". OPNET's 		*/
	/* statistic "capture mode" feature will be used to			*/
	/* record it in <units>/sec.								*/
	op_stat_write(packet_load_handle,     1.0);
	op_stat_write(packet_sec_load_handle, 1.0);

	op_stat_write(bit_load_handle,    pk_size);
    op_stat_write(bit_sec_load_handle,pk_size);

	if (op_pk_nfd_set (eth_pkptr, "data", llc_pkptr) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to insert LLC data into outgoing frame.",
			OPC_NIL, OPC_NIL);
		}

	/* Assign the destination address for the new frame. */
	if (op_pk_nfd_set_int64 (eth_pkptr, "dst_addr", dest_addr) == OPC_COMPCODE_FAILURE)
		{
		eth_mac_error ("Unable to set destination address in outgoing frame.",
			OPC_NIL, OPC_NIL);
		}

	/* Assign this station's address to the source address field. */
	if (promis == 0)
		{
		if (op_pk_nfd_set_int64 (eth_pkptr, "src_addr", my_address) == OPC_COMPCODE_FAILURE)
			{
			eth_mac_error ("Unable to set source address in outgoing frame.",
				OPC_NIL, OPC_NIL);
			}
		}
	else
		{
		op_ici_attr_get_int64 (iciptr, "src_addr", &src_addr);
		op_pk_nfd_set_int64 (eth_pkptr, "src_addr", src_addr);
		}

	/* Assign the protocol type, if found in ICI. */
	if (op_ici_attr_exists (iciptr, "protocol_type"))
		{
		if (op_ici_attr_get (iciptr, "protocol_type", &protocol_type)
			== OPC_COMPCODE_FAILURE)
			{
			eth_mac_error ("Unable to read protocol type from ICI.",
				"The ICI does have a \"protocol_type\" field.",
				"Some other error must have occurred.");
			}
		if (op_pk_nfd_set (eth_pkptr, "type", protocol_type) == OPC_COMPCODE_FAILURE)
			{
			eth_mac_error ("Unable to set protocol type in outgoing frame.",
				OPC_NIL, OPC_NIL);
			}
		} 

	/* Add the self Object ID so that the same packet received back can be discarded */
	op_pk_nfd_set (eth_pkptr, "last_sent_MAC_ID", op_id_self()); 


	/* Apply padding to the outgoing frame, if necessary. */
	if (op_pk_total_size_get (eth_pkptr) < MIN_FRAME_SIZE + PREAMBLE_SIZE)
		{
		if (op_pk_total_size_set (eth_pkptr, MIN_FRAME_SIZE + PREAMBLE_SIZE)
			== OPC_COMPCODE_FAILURE)
			{
			eth_mac_warn ("Unable to set total size of outgoing frame.", OPC_NIL, OPC_NIL);
			}	
		}

	

	/* Enqueue the now assembled packet behind any other waiting packets. */
	if (op_subq_pk_insert (0, eth_pkptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
		{
		/* Couldn't enqueue the packet. */
		eth_mac_warn ("Unable to enqueue outgoing frame: subqueue may be full.",
			"Frame will be discarded.", OPC_NIL);
		op_pk_destroy (eth_pkptr);		
		} 

	FOUT;
	}


static void
eth_mac_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (eth_mac_error (msg0, msg1, msg2));

	op_sim_end ("Error in Ethernet medium access control model (eth_mac_v2):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
eth_mac_warn (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print a warning message and resume. **/
	FIN (eth_gen_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from Ethernet medium access control model (eth_mac_v2):",
		msg0, msg1, msg2, OPC_NIL);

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
	void eth_mac_v2 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_eth_mac_v2_init (int * init_block_ptr);
	void _op_eth_mac_v2_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_eth_mac_v2_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_eth_mac_v2_alloc (VosT_Obtype, int);
	void _op_eth_mac_v2_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
eth_mac_v2 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (eth_mac_v2 ());

		{
		/* Temporary Variables */
		Packet*		tx_frame;
		double		backoff_slots;
		Evhandle	evh;
		char		str [512];
		Objid		tx_comp_attr_objid;
		int			my_32bit_address;
		
		/* TVs necessary to determine the packet streams to use from/to IP and IPX.	**/
		Objid				mod_objid;
		List*				proc_record_handle_list_ptr;
		OmsT_Pr_Handle		proc_record_handle;
		int					intrpt_strm;
		int					intrpt_type;
		/* End of Temporary Variables */


		FSM_ENTER ("eth_mac_v2")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "INIT", "eth_mac_v2 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [INIT enter execs]", state0_enter_exec)
				{
				/* Determine the MAC address from the attribute */
				my_objid = op_id_self ();
				
				/* Obtain the objid of ethcoax mac parameters */
				op_ima_obj_attr_get (my_objid, "MAC Parameters", &mac_comp_objid);
				mac_attr_objid = op_topo_child (mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
				
				/* Obtain the address handle assigned to this node. The string	*/
				/* "MAC Addresses" rendezvous with other MACs to guarantee		*/
				/* unique addresses across all MAC types. The OMS_AA package	*/
				/* handles this feature.										*/
				oms_aa_handle = oms_aa_address_handle_get ("MAC Addresses", "Address");
				
				/*	Register load-based statistic handles.						*/
				packet_load_handle     = op_stat_reg ("Ethcoax.Load (packets)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				bit_load_handle        = op_stat_reg ("Ethcoax.Load (bits)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				packet_sec_load_handle = op_stat_reg ("Ethcoax.Load (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				bit_sec_load_handle    = op_stat_reg ("Ethcoax.Load (bits/sec)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/*	Register collision-related statistic handles.				*/
				collision_num_handle   = op_stat_reg ("Ethcoax.Collision Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/*	Register throughput-based statistic handles.				*/
				packet_thru_handle     = op_stat_reg ("Ethcoax.Traffic Received (packets)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				bit_thru_handle        = op_stat_reg ("Ethcoax.Traffic Received (bits)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				packet_sec_thru_handle = op_stat_reg ("Ethcoax.Traffic Received (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				bit_sec_thru_handle    = op_stat_reg ("Ethcoax.Traffic Received (bits/sec)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/*	Register delay statistics.									*/
				ete_handle             = op_stat_reg ("Ethcoax.Delay (sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				global_ete_handle      = op_stat_reg ("Ethcoax.Delay (sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				/*	Register statistics related to frame transmission.			*/
				retrans_handle         = op_stat_reg ("Ethcoax.Transmission Attempts", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				frame_handle           = op_stat_reg ("Ethcoax.Frame Waiting",         OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/* Schedule a self interrupt for this process at the current time to allow 
				other Ethernet MAC addresses to be assigned. */
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"eth_mac_v2")


			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "INIT", "eth_mac_v2 [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [INIT exit execs]", state0_exit_exec)
				{
				/* Obtain the address assigned to this node.			*/
				if (op_ima_obj_attr_get (mac_attr_objid, "Address", &my_32bit_address)
					== OPC_COMPCODE_FAILURE)
					{
					eth_mac_error ("Unable to read station address attribute.", OPC_NIL, OPC_NIL);
					}
				
				/* Perform auto-addressing for the MAC address. Apart	*/
				/* from dynamically addresses, if auto-assigned, the	*/
				/* address resolution function also detects duplicate	*/
				/* static assignments. By default, each address is		*/
				/* considered as being a valid destination unless it is	*/
				/* explicitly set.										*/
				oms_aa_address_resolve (oms_aa_handle, mac_attr_objid, &my_32bit_address);
				
				/* Initialize and export the frame-waiting variable used	*/
				/* by deference process in computing deference intervals.	*/
				frame_waiting = 0.0;
				op_stat_write (frame_handle, frame_waiting);
				
				/* Obtain the node's object id. */
				own_node_objid = op_topo_parent (my_objid);
				
				/* Obtain the process's process handle. */
				own_prohandle = op_pro_self ();
				
				/* Obtain the name of the process. */
				op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
				
				/* Register this Ethernet MAC process in the model-wide registry.	*/
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid, my_objid,
					own_prohandle, proc_model_name);
				
				/* Register the protocol attribute and mac type info of this		*/
				/* process into the model-wide registry. 							*/
				oms_pr_attr_set (own_process_record_handle, "protocol", OMSC_PR_STRING, "mac", OPC_NIL);
				oms_pr_attr_set (own_process_record_handle, "mac_type", OMSC_PR_STRING, "eth", OPC_NIL);
				
				/* Determine object identifier of transmitter connecting	*/
				/* the MAC layer to the bus.  This Objid is needed to abort	*/
				/* collided transmissions in the "COLLISION" state.			*/
				tx_objid = op_topo_assoc (op_id_self (), OPC_TOPO_ASSOC_OUT,
					OPC_OBJTYPE_BUTX, LOW_LAYER_OUTPUT_STREAM);
				if (tx_objid == OPC_OBJID_INVALID)
					{
					eth_mac_error ("Unable to get Objid of transmitter module.",
						"Node model is probably incorrect; make sure that",
						"eth_mac connects to a bus transmitter through output stream 0.");
					}	 
				
				/* Get the compound attribute tx id */
				op_ima_obj_attr_get (tx_objid, "channel", &tx_comp_attr_objid);
				if (tx_comp_attr_objid == OPC_OBJID_INVALID)
					{
					eth_mac_error("Unable to get Objid of transmitter compound attribute",OPC_NIL,OPC_NIL);
					}
				
				
				/* determine the bitrate used by the transmitter's channel */
				tx_channel_objid = op_topo_child (tx_comp_attr_objid, OPC_OBJTYPE_BUTXCH, 0);
				if (tx_channel_objid == OPC_OBJID_INVALID)
					{
					eth_mac_error ("Unable to get Objid of transmitter channel.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Determine the bitrate used by the transmitter's channel. */
				if (op_ima_obj_attr_get (tx_channel_objid, "data rate", &bit_rate)
					== OPC_COMPCODE_FAILURE)
					{
					eth_mac_error ("Unable to get data rate from transmitter channel.",
						OPC_NIL, OPC_NIL);
					}
				
				
				/* Create an interface control information (ICI) structure for	*/
				/* communication of parameters with the higher layer (LLC).		*/
				llc_iciptr = op_ici_create ("eth_mac_ind");
				if (llc_iciptr == OPC_NIL)
					{
					eth_mac_error ("Unable to create ICI for communication with LLC.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Get the promiscuous mode (if all packets will be accepted) */
				op_ima_obj_attr_get(mac_attr_objid, "Promiscuous Mode", &promis);
				
				/* Check if this ethernet MAC is for a port in a bridge/switch	*/
				/* node.  In this case, the MAC will not participate in any		*/
				/* encapsulation/decapsulation of frames, nor will it record	*/
				/* any statistics.												*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr, 
					"node objid", 	OMSC_PR_OBJID, 		own_node_objid, 
					"protocol", 	OMSC_PR_STRING, 	"bridge",
					OPC_NIL);				
								
				/* If the surrounding node is a bridge/switch node, the list	*/
				/* will contain an element to indicate that another process in	*/
				/* this node has registered itself as a bridge/switch.			*/
				if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
					{
					mac_port_of_a_bridge_switch_node = OPC_TRUE;
					}
								
				/* Deallocate process registry information.						*/
				while (op_prg_list_size (proc_record_handle_list_ptr))
					op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (proc_record_handle_list_ptr);
				
				
				/************************************************************************/
				/* This process can be simultaneously used to send/receive packets both	*/
				/* from IP and IPX. Since IP and IPX are implemented as separate stacks	*/
				/* each network layer can have a pair of streams associated with the	*/
				/* surrounding module. Use the OMS Process Registry to find out if both	*/
				/* or just one of the two are present in this node. For each network	*/
				/* layer implementation that is present, determine the incoming and		*/
				/* outgoing packet stream index.										*/
				/************************************************************************/
				
				
				/************************************************************************/
				/*					Find out if the IPX stack is present.				*/
				/************************************************************************/
				
				/* Create an instance of the List data structure.						*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				
				/* Discover all processes that are neighbors of the parent module and	*/
				/* that have registered a value of 'ipx_bcast_intf' for the value of	*/
				/* the 'protocol' attribute.											*/
				oms_pr_process_discover (my_objid, proc_record_handle_list_ptr,
					"node objid",   	OMSC_PR_OBJID,  (op_id_parent (my_objid)),
					"protocol",  		OMSC_PR_STRING, "ipx_bcast_intf",
					OPC_NIL);
					
				/* For each ethernet data link implementation, there should be just one	*/
				/* neighbor module hosting the 'ipx_bcast_intf' process. If this is		*/
				/* true then obtain the object ID of that neighbor module.				*/
				if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
					{
					/* Else, access the single process record handle.					*/
					proc_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (
						proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the value of the 'protocol' attribute published by the IPX*/
					/* process.															*/
					if (oms_pr_attr_get (proc_record_handle, "module objid",
						OMSC_PR_OBJID, &mod_objid) == OPC_COMPCODE_FAILURE)
						{
						eth_mac_error (
							"Failed to get value of 'module objid' attr. from OMS PR.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Determine the input and output stream indices to be used when	*/
					/* sending/receiving packets from the IPX network layer.			*/
					if (oms_tan_neighbor_streams_find (
						my_objid, mod_objid, &strm_from_ipx, &strm_to_ipx) ==
						OPC_COMPCODE_FAILURE)
						{
						eth_mac_error (
							"Failed to determine the I/P and O/P streams from and to the IPX",
							"network layer implementation.", OPC_NIL);
						}
					}
				
				/* If there is no neighbor module hosting the ipx_bcast_intf process	*/
				/* set the values of the I/P and O/P stream state vars. to OPC_INT_UNDEF*/
				else if (op_prg_list_size (proc_record_handle_list_ptr) == 0)
					{
					strm_to_ipx		= OPC_INT_UNDEF;
					strm_from_ipx	= OPC_INT_UNDEF;
					}
				
				/* If more than one neighbor module was found then flag the error and	*/
				/* exit the simulation.													*/
				else if (op_prg_list_size (proc_record_handle_list_ptr) > 1)
					{
					eth_mac_error (
						"Found more than one IPX Broadcast Intf. process registered in OMS PR.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Deallocate process registry information. Note that we do not		*/
				/* deallocate the memory referenced by the members of the process	*/
				/* record handle list. This is because the members of this list are	*/
				/* pointers to memory ALSO REFERENCED IN THE GLOBAL PROCESS REGISTRY*/
				while (op_prg_list_size (proc_record_handle_list_ptr))
					op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (proc_record_handle_list_ptr);
				
				
				/************************************************************************/
				/*					Find out if the IP stack is present.				*/
				/************************************************************************/
				
				/* Create an instance of the List data structure.						*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				
				/* Discover all processes that are neighbors of the parent module and	*/
				/* that have registered a value of 'arp' for the value of the 'protocol'*/
				/* attribute.															*/
				oms_pr_process_discover (my_objid, proc_record_handle_list_ptr,
					"node objid",   	OMSC_PR_OBJID,  (op_id_parent (my_objid)),
					"protocol",  		OMSC_PR_STRING, "arp",
					OPC_NIL);
					
				/* For each ethernet data link implementation, there should be just one	*/
				/* neighbor module hosting the 'arp' process. If this is true then		*/
				/* obtain the object ID of that neighbor module.						*/
				if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
					{
					/* Else, access the single process record handle.					*/
					proc_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (
						proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the value of the 'module objid' attribute published by	*/
					/* the arp process.													*/
					if (oms_pr_attr_get (proc_record_handle, "module objid",
						OMSC_PR_OBJID, &mod_objid) == OPC_COMPCODE_FAILURE)
						{
						eth_mac_error (
							"Failed to get value of 'module objid' attr. from OMS PR.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Determine the input and output stream indices to be used when	*/
					/* sending/receiving packets from the IP network layer.				*/
					if (oms_tan_neighbor_streams_find (
						my_objid, mod_objid, &strm_from_ip, &strm_to_ip) ==
						OPC_COMPCODE_FAILURE)
						{
						eth_mac_error (
							"Failed to determine the I/P and O/P streams from and to the IP",
							"network layer implementation.", OPC_NIL);
						}
					}
				
				/* If there is no neighbor module hosting the ipx_bcast_intf process	*/
				/* set the values of the I/P and O/P stream state vars. to OPC_INT_UNDEF*/
				else if (op_prg_list_size (proc_record_handle_list_ptr) == 0)
					{
					strm_to_ip		= OPC_INT_UNDEF;
					strm_from_ip	= OPC_INT_UNDEF;
					}
				
				/* If more than one neighbor module was found then flag the error and	*/
				/* exit the simulation.													*/
				else if (op_prg_list_size (proc_record_handle_list_ptr) > 1)
					{
					eth_mac_error (
						"Found more than one IP Addr. Res. Protocol process registered in OMS PR.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Deallocate process registry information. Note that we do not		*/
				/* deallocate the memory referenced by the members of the process	*/
				/* record handle list. This is because the members of this list are	*/
				/* pointers to memory ALSO REFERENCED IN THE GLOBAL PROCESS REGISTRY*/
				while (op_prg_list_size (proc_record_handle_list_ptr))
					op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (proc_record_handle_list_ptr);
				
				/* Schedule a self interrupt to move from the "start" state.	*/
				/* This additional state is necessary to confirm the final MAC	*/
				/* address if it is dynamically assigned (auto assigned).		*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (10, state10_enter_exec, ;, "default", "", "INIT", "start", "tr_133", "eth_mac_v2 [INIT -> start : default / ]")
				/*---------------------------------------------------------*/



			/** state (TX_WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "TX_WAIT", state1_enter_exec, "eth_mac_v2 [TX_WAIT enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TX_WAIT enter execs]", state1_enter_exec)
				{
				/* In this state the MAC layer waits for a new	*/
				/* frame to arrive from the higher layer.		*/
				
				/* Physical layer events are not of interest and	*/
				/* may be masked out until frame processing begins.	*/
				eth_mac_phys_layer_ignore ();
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"eth_mac_v2")


			/** state (TX_WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "TX_WAIT", "eth_mac_v2 [TX_WAIT exit execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TX_WAIT exit execs]", state1_exit_exec)
				{
				/* Store interrupt related information into			*/
				/* temporary variables for quick access.			*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				
				/* If the event was an arrival from the physical	*/
				/* layer, accept and decapsulate the packet.		*/
				if (intrpt_type == OPC_INTRPT_STRM &&
					intrpt_strm == LOW_LAYER_INPUT_STREAM)
					{
					eth_mac_phys_pk_accept ();
					}
				
				/* Otherwise, if the event is an arrival from the	*/
				/* higher layer, accept and enqueue the packet.		*/
				else if (intrpt_type == OPC_INTRPT_STRM &&
					((intrpt_strm == strm_from_ip) ||
					(intrpt_strm == strm_from_ipx) ||
					(intrpt_strm == HIGH_LAYER_INPUT_STREAM)))
					{
					eth_mac_llc_pk_accept ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (TX_WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TX_WAIT trans conditions]", state1_trans_conds)
			FSM_INIT_COND (FRAME_ARRIVAL && !QUEUE_EMPTY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("TX_WAIT")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "FRAME_ARRIVAL && !QUEUE_EMPTY", "", "TX_WAIT", "FRM_START", " ", "eth_mac_v2 [TX_WAIT -> FRM_START : FRAME_ARRIVAL && !QUEUE_EMPTY / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "TX_WAIT", "TX_WAIT", " ", "eth_mac_v2 [TX_WAIT -> TX_WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (FRM_START) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "FRM_START", state2_enter_exec, "eth_mac_v2 [FRM_START enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [FRM_START enter execs]", state2_enter_exec)
				{
				/* Dequeue a new frame for transmission. */
				current_frame = op_subq_pk_remove (0, OPC_QPOS_HEAD);
				if (current_frame == OPC_NIL)
					{
					eth_mac_error ("Unable to get outgoing frame from queue.",
						"Queue is not empty: some error must have occurred.",
						OPC_NIL);
					}
				
				/* Initialize transmission state variables. */
				attempts = 0;
				tx_comp_status = STATUS_OK;
				frame_waiting = 1;
				
				/* Notify the deference process that a frame is waiting. */
				op_stat_write (frame_handle, 1.0);
				
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (FRM_START) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "FRM_START", "eth_mac_v2 [FRM_START exit execs]")


			/** state (FRM_START) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [FRM_START trans conditions]", state2_trans_conds)
			FSM_INIT_COND (DEFERENCE_OFF)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("FRM_START")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "DEFERENCE_OFF", "", "FRM_START", "TX_START", " ", "eth_mac_v2 [FRM_START -> TX_START : DEFERENCE_OFF / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "default", "", "FRM_START", "DEF_WAIT", " ", "eth_mac_v2 [FRM_START -> DEF_WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (DEF_WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "DEF_WAIT", state3_enter_exec, "eth_mac_v2 [DEF_WAIT enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [DEF_WAIT enter execs]", state3_enter_exec)
				{
				/* Enable physical layer events. */
				eth_mac_phys_layer_listen ();
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"eth_mac_v2")


			/** state (DEF_WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "DEF_WAIT", "eth_mac_v2 [DEF_WAIT exit execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [DEF_WAIT exit execs]", state3_exit_exec)
				{
				/* Store interrupt related information into			*/
				/* temporary variables for quick access.			*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				
				/* If the event was an arrival from the physical	*/
				/* layer, accept and decapsulate the packet.		*/
				if (intrpt_type == OPC_INTRPT_STRM &&
					intrpt_strm == LOW_LAYER_INPUT_STREAM)
					{
					eth_mac_phys_pk_accept ();
					}
				
				/* Otherwise, if the event is an arrival from the	*/
				/* higher layer, accept and enqueue the packet.		*/
				else if (intrpt_type == OPC_INTRPT_STRM &&
					((intrpt_strm == strm_from_ip) ||
					(intrpt_strm == strm_from_ipx) ||
					(intrpt_strm == HIGH_LAYER_INPUT_STREAM)))
					{
					eth_mac_llc_pk_accept ();
					}
				
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (DEF_WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [DEF_WAIT trans conditions]", state3_trans_conds)
			FSM_INIT_COND (DEFERENCE_LOW)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("DEF_WAIT")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "DEFERENCE_LOW", "", "DEF_WAIT", "TX_START", " ", "eth_mac_v2 [DEF_WAIT -> TX_START : DEFERENCE_LOW / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "default", "", "DEF_WAIT", "DEF_WAIT", " ", "eth_mac_v2 [DEF_WAIT -> DEF_WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (TX_START) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "TX_START", state4_enter_exec, "eth_mac_v2 [TX_START enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TX_START enter execs]", state4_enter_exec)
				{
				/* Deference variable is low, so transmission can	*/
				/* begin now.  Create a copy of the current frame.	*/
				tx_frame = op_pk_copy (current_frame);
				if (tx_frame == OPC_NIL)
					{
					eth_mac_error ("Unable to copy current outgoing frame.",
						OPC_NIL, OPC_NIL);
					}
				
				/* Increment the number of attempts made	*/
				/* so far on the current frame.				*/
				attempts++;
				
				/* The frame is no longer waiting.	*/
				/* Notify the deference process.	*/
				frame_waiting = 0;
				op_stat_write (frame_handle, frame_waiting);
				
				/* Allow for debugger breaking at this point. */
				op_prg_odb_bkpt ("tx_start");
				
				if (op_prg_odb_pktrace_active (tx_frame))
					{
					sprintf (str, "packet id (" SIMC_PK_ID_FMT ")", op_pk_id (tx_frame));
					op_prg_odb_print_major ("Sending New Frame", str, OPC_NIL);
					}
				
				/* Record the start time for the transmission attempt	*/
				/* in order to determine if late collisions (collisions	*/
				/* beyond one slot time) occur.							*/
				frame_start_time = op_sim_time ();
				
				
				
				/* send frame to bus transmitter */
				op_pk_send (tx_frame, LOW_LAYER_OUTPUT_STREAM);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (TX_START) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "TX_START", "eth_mac_v2 [TX_START exit execs]")


			/** state (TX_START) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "TX_START", "TXEV_WAIT", " ", "eth_mac_v2 [TX_START -> TXEV_WAIT : default / ]")
				/*---------------------------------------------------------*/



			/** state (TXEV_WAIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "TXEV_WAIT", state5_enter_exec, "eth_mac_v2 [TXEV_WAIT enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TXEV_WAIT enter execs]", state5_enter_exec)
				{
				/* Enable physical layer events. */
				eth_mac_phys_layer_listen ();
				
				
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"eth_mac_v2")


			/** state (TXEV_WAIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "TXEV_WAIT", "eth_mac_v2 [TXEV_WAIT exit execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TXEV_WAIT exit execs]", state5_exit_exec)
				{
				/* Store interrupt related information into			*/
				/* temporary variables for quick access.			*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				
				/* If the event was an arrival from the physical 	*/
				/* layer, accept and decapsulate the packet.		*/
				if (intrpt_type == OPC_INTRPT_STRM &&
					intrpt_strm == LOW_LAYER_INPUT_STREAM)
					{
					eth_mac_phys_pk_accept ();
					}
				
				/* Otherwise, if the event is an arrival from the	*/
				/* higher layer, accept and enqueue the packet.		*/
				else if (intrpt_type == OPC_INTRPT_STRM &&
					((intrpt_strm == strm_from_ip) ||
					(intrpt_strm == strm_from_ipx) ||
					(intrpt_strm == HIGH_LAYER_INPUT_STREAM)))
					{
					eth_mac_llc_pk_accept ();
					}
				
				if (XMITTING_LOW)
					{
					op_stat_write (retrans_handle, attempts);
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (TXEV_WAIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TXEV_WAIT trans conditions]", state5_trans_conds)
			FSM_INIT_COND (COLL_DET_HIGH)
			FSM_TEST_COND (XMITTING_LOW)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("TXEV_WAIT")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 6, state6_enter_exec, SET_ENTRY;;, "COLL_DET_HIGH", "SET_ENTRY;", "TXEV_WAIT", "COLLISION", " ", "eth_mac_v2 [TXEV_WAIT -> COLLISION : COLL_DET_HIGH / SET_ENTRY;]")
				FSM_CASE_TRANSIT (1, 9, state9_enter_exec, ;, "XMITTING_LOW", "", "TXEV_WAIT", "FRM_END", " ", "eth_mac_v2 [TXEV_WAIT -> FRM_END : XMITTING_LOW / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "default", "", "TXEV_WAIT", "TXEV_WAIT", " ", "eth_mac_v2 [TXEV_WAIT -> TXEV_WAIT : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (COLLISION) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "COLLISION", state6_enter_exec, "eth_mac_v2 [COLLISION enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [COLLISION enter execs]", state6_enter_exec)
				{
				if (!reentry)
					{
					/* A collision has occured.  Continue transmitting for	*/
					/* JAM_SIZE bit-times, at which time the transmission	*/
					/* will be aborted.										*/
					op_stat_write (collision_num_handle, 1.0);
					evh = op_intrpt_schedule_self (op_sim_time () + JAM_SIZE / bit_rate, 0);
					if (op_ev_valid (evh) == OPC_FALSE)
						{
						eth_mac_error ("Unable to schedule end of post-collision jamming.",
							OPC_NIL, OPC_NIL);
						}
				
					/* During the jam period, ignore physical layer events. */
					eth_mac_phys_layer_ignore ();
				
					/* Compute time from leading edge of frame to	*/
					/* the time at which the collision occurred.	*/
					frag_time = op_sim_time () - frame_start_time;
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"eth_mac_v2")


			/** state (COLLISION) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "COLLISION", "eth_mac_v2 [COLLISION exit execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [COLLISION exit execs]", state6_exit_exec)
				{
				/* Store interrupt related information into			*/
				/* temporary variables for quick access.			*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				
				/* If the event was an arrival from the physical	*/
				/* layer, accept and decapsulate the packet.		*/
				if (intrpt_type == OPC_INTRPT_STRM &&
					intrpt_strm == LOW_LAYER_INPUT_STREAM)
					{
					eth_mac_phys_pk_accept ();
					}
				
				/* Otherwise, if the event is an arrival from the	*/
				/* higher layer, accept and enqueue the packet.		*/
				else if (intrpt_type == OPC_INTRPT_STRM &&
					((intrpt_strm == strm_from_ip) ||
					(intrpt_strm == strm_from_ipx) ||
					(intrpt_strm == HIGH_LAYER_INPUT_STREAM)))
					{
					eth_mac_llc_pk_accept ();
					}
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (COLLISION) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [COLLISION trans conditions]", state6_trans_conds)
			FSM_INIT_COND (JAM_END)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("COLLISION")
			FSM_PROFILE_SECTION_OUT (state6_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 7, state7_enter_exec, ;, "JAM_END", "", "COLLISION", "TX_ABORT", " ", "eth_mac_v2 [COLLISION -> TX_ABORT : JAM_END / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, SET_REENTRY;;, "default", "SET_REENTRY;", "COLLISION", "COLLISION", " ", "eth_mac_v2 [COLLISION -> COLLISION : default / SET_REENTRY;]")
				}
				/*---------------------------------------------------------*/



			/** state (TX_ABORT) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "TX_ABORT", state7_enter_exec, "eth_mac_v2 [TX_ABORT enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TX_ABORT enter execs]", state7_enter_exec)
				{
				/* Jamming bit sequence has been transmitted.	*/
				/* Stop the remainder of the packet from being	*/
				/* transmitted.									*/
				if (op_ima_obj_command (tx_channel_objid, "abort") == OPC_COMPCODE_FAILURE)
					{
					eth_mac_warn ("Unable to issue ABORT command to transmitter channel.",
						OPC_NIL, OPC_NIL);
					}
				
				/* If the length of the fragment is greater		*/
				/* than a slot time, this is a late collision.	*/
				if (frag_time > SLOT_TIME)
					tx_comp_status = STATUS_ERR_LATE_COLL;
				else if (attempts >= ATTEMPT_LIMIT)
					tx_comp_status = STATUS_ERR_EXCESS_COLL;
				else
					tx_comp_status = STATUS_RETRANSMIT_PENDING;
				
				
					
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (TX_ABORT) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "TX_ABORT", "eth_mac_v2 [TX_ABORT exit execs]")


			/** state (TX_ABORT) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [TX_ABORT trans conditions]", state7_trans_conds)
			FSM_INIT_COND (EXCESS_COL || LATE_COL)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("TX_ABORT")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 9, state9_enter_exec, ;, "EXCESS_COL || LATE_COL", "", "TX_ABORT", "FRM_END", " ", "eth_mac_v2 [TX_ABORT -> FRM_END : EXCESS_COL || LATE_COL / ]")
				FSM_CASE_TRANSIT (1, 8, state8_enter_exec, SET_ENTRY;;, "default", "SET_ENTRY;", "TX_ABORT", "BACKOFF", " ", "eth_mac_v2 [TX_ABORT -> BACKOFF : default / SET_ENTRY;]")
				}
				/*---------------------------------------------------------*/



			/** state (BACKOFF) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "BACKOFF", state8_enter_exec, "eth_mac_v2 [BACKOFF enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [BACKOFF enter execs]", state8_enter_exec)
				{
				if (!reentry)
					{
					/* Compute backoff interval using truncated	*/
					/* binary exponential process.				*/
				
					/* Unit for retransmission scheduling is the slot time and	*/
					/* the upper bound is based on number of transmissions to	*/
					/* to date of the current frame.							*/
				
					/* If this is the first attempt, there	*/
					/* are two possible backoff slots.		*/
					if (attempts == 1)
						max_backoff = 2;
				
					/* Otherwise the number of possible slots grows		*/
					/* exponentially until it exceeds a fixed limit.	*/
					else if (attempts <= BACKOFF_LIMIT)
						max_backoff = max_backoff * 2;
				
					/* Obtain a uniformly distributed random integer	*/
					/* between 0 and the backoff limit.					*/
					backoff_slots = op_dist_uniform (max_backoff);
					if (backoff_slots == OPC_DBL_INVALID)
						{
						eth_mac_error ("Unable to choose a number of backoff slots.", OPC_NIL, OPC_NIL);
						}
				
					/* Set a timer for the end of the backoff interval. */
					evh = op_intrpt_schedule_self (op_sim_time () + (int) backoff_slots * SLOT_TIME, 0);
					if (op_ev_valid (evh) == OPC_FALSE)
						{
						eth_mac_error ("Unable to schedule end to backoff interval.", OPC_NIL, OPC_NIL);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"eth_mac_v2")


			/** state (BACKOFF) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "BACKOFF", "eth_mac_v2 [BACKOFF exit execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [BACKOFF exit execs]", state8_exit_exec)
				{
				/* Store interrupt related information into			*/
				/* temporary variables for quick access.			*/
				intrpt_type = op_intrpt_type ();
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					}
				
				/* If the event was an arrival from the physical	*/
				/* layer, accept and decapsulate the packet.		*/
				if (intrpt_type == OPC_INTRPT_STRM &&
					intrpt_strm == LOW_LAYER_INPUT_STREAM)
					{
					eth_mac_phys_pk_accept ();
					}
				
				/* Otherwise, if the event is an arrival from the	*/
				/* higher layer, accept and enqueue the packet.		*/
				else if (intrpt_type == OPC_INTRPT_STRM &&
					((intrpt_strm == strm_from_ip) ||
					(intrpt_strm == strm_from_ipx) ||
					(intrpt_strm == HIGH_LAYER_INPUT_STREAM)))
					{
					eth_mac_llc_pk_accept ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (BACKOFF) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [BACKOFF trans conditions]", state8_trans_conds)
			FSM_INIT_COND (BACKOFF_END && DEFERENCE_OFF)
			FSM_TEST_COND (BACKOFF_END && DEFERENCE_ON)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("BACKOFF")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "BACKOFF_END && DEFERENCE_OFF", "", "BACKOFF", "TX_START", " ", "eth_mac_v2 [BACKOFF -> TX_START : BACKOFF_END && DEFERENCE_OFF / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, SET_FRM_WAIT;;, "BACKOFF_END && DEFERENCE_ON", "SET_FRM_WAIT;", "BACKOFF", "DEF_WAIT", " ", "eth_mac_v2 [BACKOFF -> DEF_WAIT : BACKOFF_END && DEFERENCE_ON / SET_FRM_WAIT;]")
				FSM_CASE_TRANSIT (2, 8, state8_enter_exec, SET_REENTRY;;, "default", "SET_REENTRY;", "BACKOFF", "BACKOFF", " ", "eth_mac_v2 [BACKOFF -> BACKOFF : default / SET_REENTRY;]")
				}
				/*---------------------------------------------------------*/



			/** state (FRM_END) enter executives **/
			FSM_STATE_ENTER_FORCED (9, "FRM_END", state9_enter_exec, "eth_mac_v2 [FRM_END enter execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [FRM_END enter execs]", state9_enter_exec)
				{
				/* Enable all interrupts */
				op_intrpt_enable_all ();
				
				/* Deallocate the frame stored for retransmission purposes. */
				op_pk_destroy (current_frame);
				
				/* Record extra data-points to enable proper computation of	*/
				/* the "sum/time" based statistics.							*/
				op_stat_write(bit_sec_load_handle,    0.0);
				op_stat_write(packet_sec_load_handle, 0.0);
				
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** state (FRM_END) exit executives **/
			FSM_STATE_EXIT_FORCED (9, "FRM_END", "eth_mac_v2 [FRM_END exit execs]")


			/** state (FRM_END) transition processing **/
			FSM_PROFILE_SECTION_IN ("eth_mac_v2 [FRM_END trans conditions]", state9_trans_conds)
			FSM_INIT_COND (QUEUE_EMPTY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("FRM_END")
			FSM_PROFILE_SECTION_OUT (state9_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "QUEUE_EMPTY", "", "FRM_END", "TX_WAIT", " ", "eth_mac_v2 [FRM_END -> TX_WAIT : QUEUE_EMPTY / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "FRM_END", "FRM_START", " ", "eth_mac_v2 [FRM_END -> FRM_START : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (start) enter executives **/
			FSM_STATE_ENTER_UNFORCED (10, "start", state10_enter_exec, "eth_mac_v2 [start enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (21,"eth_mac_v2")


			/** state (start) exit executives **/
			FSM_STATE_EXIT_UNFORCED (10, "start", "eth_mac_v2 [start exit execs]")
				FSM_PROFILE_SECTION_IN ("eth_mac_v2 [start exit execs]", state10_exit_exec)
				{
				/* Obtain the address assigned to this node as it might		*/
				/* have changed during auto-addressing.						*/
				op_ima_obj_attr_get (mac_attr_objid, "Address", &my_32bit_address); 
				
				/* Store the address as 64-bit integer, since ARP was		*/
				/* enhanced to support 48-bit MAC addresses.				*/
				my_address = my_32bit_address;
				
				/* Register station's MAC address into model-wide 			*/
				/* registery, since the address assignment is final now.	*/
				oms_pr_attr_set (own_process_record_handle,
					"address",				OMSC_PR_INT64,		my_address,
					"protocol",				OMSC_PR_STRING,		"mac",
					"mac_type",				OMSC_PR_STRING,		"eth_coax",
					"auto address handle",	OMSC_PR_POINTER,	oms_aa_handle,
					OPC_NIL);
				
				/* Set the destination as an invalid destination if the MAC	*/
				/* is part of a  bridge/switch.								*/
				if (mac_port_of_a_bridge_switch_node == OPC_TRUE)
					oms_aa_dest_status_set (oms_aa_handle, (int) my_address, OmsC_Aa_Invalid_Destination);
				}
				FSM_PROFILE_SECTION_OUT (state10_exit_exec)


			/** state (start) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "start", "TX_WAIT", "tr_134", "eth_mac_v2 [start -> TX_WAIT : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"eth_mac_v2")
		}
	}




void
_op_eth_mac_v2_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_eth_mac_v2_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_eth_mac_v2_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_eth_mac_v2_svar function. */
#undef frame_waiting
#undef attempts
#undef tx_comp_status
#undef max_backoff
#undef current_frame
#undef arriv_frame
#undef frame_start_time
#undef llc_iciptr
#undef tx_objid
#undef tx_channel_objid
#undef my_address
#undef my_objid
#undef bit_rate
#undef frag_time
#undef reentry
#undef promis
#undef mac_port_of_a_bridge_switch_node
#undef own_process_record_handle
#undef own_node_objid
#undef own_prohandle
#undef proc_model_name
#undef frame_handle
#undef packet_load_handle
#undef bit_load_handle
#undef packet_sec_load_handle
#undef bit_sec_load_handle
#undef collision_num_handle
#undef packet_thru_handle
#undef bit_thru_handle
#undef packet_sec_thru_handle
#undef bit_sec_thru_handle
#undef ete_handle
#undef global_ete_handle
#undef retrans_handle
#undef eth_mac_global_ete_delay
#undef strm_to_ip
#undef strm_from_ip
#undef strm_to_ipx
#undef strm_from_ipx
#undef oms_aa_handle
#undef mac_comp_objid
#undef mac_attr_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_eth_mac_v2_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_eth_mac_v2_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (eth_mac_v2)",
		sizeof (eth_mac_v2_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_eth_mac_v2_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	eth_mac_v2_state * ptr;
	FIN_MT (_op_eth_mac_v2_alloc (obtype))

	ptr = (eth_mac_v2_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "eth_mac_v2 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_eth_mac_v2_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	eth_mac_v2_state		*prs_ptr;

	FIN_MT (_op_eth_mac_v2_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (eth_mac_v2_state *)gen_ptr;

	if (strcmp ("frame_waiting" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->frame_waiting);
		FOUT
		}
	if (strcmp ("attempts" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->attempts);
		FOUT
		}
	if (strcmp ("tx_comp_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tx_comp_status);
		FOUT
		}
	if (strcmp ("max_backoff" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_backoff);
		FOUT
		}
	if (strcmp ("current_frame" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->current_frame);
		FOUT
		}
	if (strcmp ("arriv_frame" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->arriv_frame);
		FOUT
		}
	if (strcmp ("frame_start_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->frame_start_time);
		FOUT
		}
	if (strcmp ("llc_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->llc_iciptr);
		FOUT
		}
	if (strcmp ("tx_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tx_objid);
		FOUT
		}
	if (strcmp ("tx_channel_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tx_channel_objid);
		FOUT
		}
	if (strcmp ("my_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_address);
		FOUT
		}
	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("bit_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_rate);
		FOUT
		}
	if (strcmp ("frag_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->frag_time);
		FOUT
		}
	if (strcmp ("reentry" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reentry);
		FOUT
		}
	if (strcmp ("promis" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->promis);
		FOUT
		}
	if (strcmp ("mac_port_of_a_bridge_switch_node" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_port_of_a_bridge_switch_node);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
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
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	if (strcmp ("frame_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->frame_handle);
		FOUT
		}
	if (strcmp ("packet_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_load_handle);
		FOUT
		}
	if (strcmp ("bit_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_load_handle);
		FOUT
		}
	if (strcmp ("packet_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_sec_load_handle);
		FOUT
		}
	if (strcmp ("bit_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_sec_load_handle);
		FOUT
		}
	if (strcmp ("collision_num_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->collision_num_handle);
		FOUT
		}
	if (strcmp ("packet_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_thru_handle);
		FOUT
		}
	if (strcmp ("bit_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_thru_handle);
		FOUT
		}
	if (strcmp ("packet_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_sec_thru_handle);
		FOUT
		}
	if (strcmp ("bit_sec_thru_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_sec_thru_handle);
		FOUT
		}
	if (strcmp ("ete_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_handle);
		FOUT
		}
	if (strcmp ("global_ete_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ete_handle);
		FOUT
		}
	if (strcmp ("retrans_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->retrans_handle);
		FOUT
		}
	if (strcmp ("eth_mac_global_ete_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->eth_mac_global_ete_delay);
		FOUT
		}
	if (strcmp ("strm_to_ip" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_to_ip);
		FOUT
		}
	if (strcmp ("strm_from_ip" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_from_ip);
		FOUT
		}
	if (strcmp ("strm_to_ipx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_to_ipx);
		FOUT
		}
	if (strcmp ("strm_from_ipx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->strm_from_ipx);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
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
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

