/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/tr/tr_llc_interface_v2.pr.c (34768 bytes, 1021 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: tr_llc_interface_v2.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char tr_llc_interface_v2_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include	"tr_addr_resolve_sup.h"
#include	"tr_support.h"
#include	"tr_notif_log_support.h"
#include	"oms_tan.h"
#include	"oms_vlan_support.h"

/* Time to forward token. */
#define TRC_FORWARD_TOKEN	3

/* Priority of packet. */
#define PRIORITY			1

/* Default packet priority. */
#define TRC_REQ_PRI_DEFAULT	1

/* Transition macros.	*/
#define	SHARED_MODE		(Tr_Share->mac_op_mode == TrC_Mac_Shared)
#define	SWITCHED_MODE	(Tr_Share->mac_op_mode == TrC_Mac_Switched)
#define	PKT_ARRIVAL		(intrpt_type == OPC_INTRPT_STRM)
#define	TXN_END			(intrpt_type == OPC_INTRPT_SELF)

#define	TXN_END_TIME		-10
#define	HIGHER_LAYER_NOTIF	-20
#define TAG_IS_NOT_SET		-5

/* Function declarations */
static void			tr_install_new_PDU_attrs ();
static void			tr_llc_error (const char* msg0, const char* msg1, const char* msg2);
static void			tr_llc_warn (const char* msg0, const char* msg1, const char* msg2);
static void			tr_llc_interface_load_stat_update (double bit_load);
static void			tr_llc_encap_mode_pk_arrival_handle (Packet* mac_pkptr, Packet* llc_pkptr);
static void			tr_switched_mode_pkt_send (Packet* mac_frame_ptr);

EXTERN_C_BEGIN
/* Declaration of function defined in tr_mac_op_v2 process model. */
extern int			tr_pk_info (int what, Packet* pkptr);
EXTERN_C_END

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
	TrT_Share*	             		Tr_Share                                        ;	/* Holds important variables passed from the parent */
	                        		                                                	/* process (tr_mac_op_v2). */
	Stathandle	             		packet_load_handle                              ;	/* Statistic handles. */
	Stathandle	             		bit_load_handle                                 ;
	Stathandle	             		packet_sec_load_handle                          ;
	Stathandle	             		bit_sec_load_handle                             ;
	Stathandle	             		comp_ind_handle                                 ;
	double	                 		txn_channel_idle_time                           ;	/* Time at which the transmitting channel goes free. */
	Evhandle	               		txn_channel_idle_time_evh                       ;
	TrT_Sim_Eff_Mode	       		tr_sim_eff_mode                                 ;	/* Transmission efficiency mechanism. */
	Objid	                  		dest_mac_objid                                  ;
	int	                    		dest_strm_index                                 ;
	} tr_llc_interface_v2_state;

#define Tr_Share                		op_sv_ptr->Tr_Share
#define packet_load_handle      		op_sv_ptr->packet_load_handle
#define bit_load_handle         		op_sv_ptr->bit_load_handle
#define packet_sec_load_handle  		op_sv_ptr->packet_sec_load_handle
#define bit_sec_load_handle     		op_sv_ptr->bit_sec_load_handle
#define comp_ind_handle         		op_sv_ptr->comp_ind_handle
#define txn_channel_idle_time   		op_sv_ptr->txn_channel_idle_time
#define txn_channel_idle_time_evh		op_sv_ptr->txn_channel_idle_time_evh
#define tr_sim_eff_mode         		op_sv_ptr->tr_sim_eff_mode
#define dest_mac_objid          		op_sv_ptr->dest_mac_objid
#define dest_strm_index         		op_sv_ptr->dest_strm_index

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	tr_llc_interface_v2_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((tr_llc_interface_v2_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
tr_llc_encap_mode_pk_arrival_handle (Packet* mac_frame_ptr, Packet* llc_pkptr)
	{
	Ici*			ici_ptr;
	OpT_Int64		dest_addr;
	int				protocol_type;
	int				req_pri = TRC_REQ_PRI_DEFAULT;
	OpT_Int64		src_addr;
	int				vid;
	OmsT_Vlan_Tag*	tag_ptr = OPC_NIL;
	OpT_Int64		vmac_addr = -1;
	
	/** Handles LLC packet arrivals when MAC is		**/
	/**	operating the encap/decap mode.				**/
	FIN (tr_llc_encap_mode_pk_arrival_handle (mac_pkptr, llc_pkptr));

	/* Obtain the interface control information		*/
	/* associated with the incoming frame.			*/
	ici_ptr = op_intrpt_ici ();
	if (ici_ptr == OPC_NIL)
		{
		tr_llc_error ("Unable to get ICI accompanying LLC frame.", OPC_NIL, OPC_NIL);
		}

	/* Extract the destination address.				*/
	if (op_ici_attr_get_int64 (ici_ptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
		{
		tr_llc_error ("Unable to get destination address of outgoing LLC frame.",
		OPC_NIL, OPC_NIL);
    	}

	/* Extract the protocol type field				*/
	if (op_ici_attr_get (ici_ptr, "protocol_type", &protocol_type) == OPC_COMPCODE_FAILURE)
		{
		tr_llc_error ("Unable to get destination address of outgoing LLC frame.",
		OPC_NIL, OPC_NIL);
    	}
	
	/* Check whether the ICI associated with the stream interrupt	*/
	/* conveying any VLAN classification. If we are in a			*/
	/* bridge/switch node, then the ICI may contain a tag with VLAN	*/
	/* information. If the packet is coming from ARP then the ICI	*/
	/* may contain a valid VID indicating the packet's VLAN			*/
	/* classification.												*/
	if (op_ici_attr_exists (ici_ptr, "vlan_id") == OPC_TRUE)
		{
		/* Get the VID from the ICI.								*/
		op_ici_attr_get (ici_ptr, "vlan_id", &vid);
		
		/* If it is a valid VID create a tag that will be the		*/
		/* section of the Ethernet header and carry VLAN			*/
		/* information.												*/
		if (vid != OMSC_VLAN_NULL_VID)
			{
			tag_ptr      = oms_vlan_mac_pk_tagstruct_create ();
			tag_ptr->VID = vid;
			}
		}		
	else if (op_ici_attr_exists (ici_ptr, "vlan_tag") == OPC_TRUE)
		{
		/* Get the tag from the ICI. If the ICI doesn't contain any	*/
		/* tag then the ICI field will contain OPC_NIL.				*/
		op_ici_attr_get (ici_ptr, "vlan_tag", &tag_ptr);
		}

	/* Extract the frame priority if it has been provided; if none	*/
	/* has been provided, use a default value. 						*/
	if (op_ici_attr_exists (ici_ptr, "pri"))
		{
		if (op_ici_attr_get (ici_ptr, "pri", &req_pri) == OPC_COMPCODE_FAILURE)
			{
			tr_llc_warn ("Unable to get priority of outgoing LLC frame.", "Using default priority.", OPC_NIL);
			req_pri = TRC_REQ_PRI_DEFAULT;
			}
		}
	else
		{
		req_pri = TRC_REQ_PRI_DEFAULT;
		}

	/* Stamp the packet */
	op_pk_stamp (mac_frame_ptr);

	if ((op_pk_nfd_set (mac_frame_ptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE) ||
		(op_pk_nfd_set (mac_frame_ptr, "data",		llc_pkptr)   == OPC_COMPCODE_FAILURE) ||
		(op_pk_nfd_set (mac_frame_ptr, "priority",	req_pri)   == OPC_COMPCODE_FAILURE) ||		
		(op_pk_nfd_set (mac_frame_ptr, "protocol_type", protocol_type) == OPC_COMPCODE_FAILURE))
		{
		tr_llc_error ("Unable to set field in MAC frame.", OPC_NIL, OPC_NIL);
		}

	/* Set the VLAN ID if valid.   									*/
	if (tag_ptr != OPC_NIL)
		{
		op_pk_nfd_set (mac_frame_ptr, "tag", tag_ptr, 
						oms_vlan_mac_pk_tagstruct_copy,
						oms_vlan_mac_pk_tagstruct_destroy,
						sizeof (OmsT_Vlan_Tag));
		}
	
	/* Set the ID of the MAC in the packet field */
	op_pk_nfd_set (mac_frame_ptr, "last_sent_MAC_ID", Tr_Share->mac_objid);

	/* Check if ICI field for Virtual MAC address is set			*/
	op_ici_attr_get_int64 (ici_ptr,  "src_mac_addr", &vmac_addr);
	
	/* If Virtual Mac address is set then use it else check for		*/
	/* other conditions												*/	
	if (vmac_addr != -1)
		{
		/* Set the source Mac address as Virtual Mac address		*/	
		src_addr = vmac_addr;
		
		/* Update the src_addr field in the packet.					*/
   		op_pk_nfd_set (mac_frame_ptr, "src_addr", src_addr);
		
		/* This ICI will also contain the HSRP info. Extract	*/
		/* that information if not already available			*/
		if ((*(Tr_Share->hsrp_info_ptr_ptr) == OPC_NIL) && (op_ici_attr_exists (ici_ptr,  "hsrp_info")))
			op_ici_attr_get (ici_ptr,  "hsrp_info", Tr_Share->hsrp_info_ptr_ptr);
		}
	else 
		{			
		/* If the MAC is in promiscous mode, then set the	*/
		/* source address from the information passed in.	*/
		if (Tr_Share->promisc)
			{
			/* When promiscuous mode is enabled, most of the time this	*/
			/* means we are operating in a bridge/switch node, but in	*/
			/* some special cases that may not be true (i.e. this mode	*/
			/* is also enabled in one-armed routers). Hence, make sure	*/
			/* being in a bridge/swicth before getting the information	*/
			/* from ICI.												*/
			if (Tr_Share->bridge_port == OPC_TRUE)
				{
				op_ici_attr_get_int64 (ici_ptr, "src_addr", &src_addr);
				}
			else
				{
				src_addr = Tr_Share->My_Address;
				}
			
			/* Update the src_addr field in the packet.		*/
			op_pk_nfd_set (mac_frame_ptr, "src_addr", src_addr);
			}
		
		else
			{
			/* MAC is not operating in promiscuous mode.	*/
			/* Set the current MAC as the source of this	*/
			/* packet.										*/
			op_pk_nfd_set (mac_frame_ptr, "src_addr", Tr_Share->My_Address);
			}
		}

	FOUT;
	}

static void
tr_switched_mode_pkt_send (Packet* pkptr)
	{
	/**	Sends packets when MAC operates in switched mode.	**/
	/**	Accounts for the txdel_zero and propdel_zero usage	**/
	/**	in the pipeline stages. Also stores the next 		**/
	/**	available time to transmit another frame.			**/
	FIN (tr_switched_mode_pkt_send (pkptr));

	/* Calculate total time the following frame would need	*/
	/* to wait until it can be transmitted.					*/
	txn_channel_idle_time = op_sim_time () + Tr_Share->prop_delay;

	/* Send the packet to the physical medium. Account for	*/
	/* the fact that the pipeline stages will not compute	*/
	/* any transmission and propagation delays.	The			*/
	/* transmission delay will be computed at the receiver.	*/
	if (Tr_Tx_Accelerate == 1)
		{
		op_pk_deliver_delayed (pkptr, dest_mac_objid, dest_strm_index, Tr_Share->prop_delay);
		}
	else
		{
		op_pk_send_delayed (pkptr, 0, Tr_Share->prop_delay);
		}

	FOUT;
	}

static void
tr_install_new_PDU_attrs ()
	{
	Packet*		pkptr;

	/** Install critical attributes of PDU at	**/
	/** head of queue into state variables.		**/	
	FIN (tr_install_new_PDU_attrs ());

    if (op_subq_empty (0) == OPC_FALSE)
		{	
		pkptr = op_subq_pk_access (0, OPC_QPOS_HEAD);
		if (pkptr == OPC_NIL)
			{
			tr_llc_warn ("Unable to access packet at head of queue.", OPC_NIL, OPC_NIL);
			}
		else
			{		
			/* Store the priority of the PDU. */
		    (*(Tr_Share->Pm_Ptr)) = tr_pk_info (PRIORITY, pkptr); 

			/* Store how much time it will take to transmit the packet. */
			(*(Tr_Share->PDU_Xmt_Time_Ptr)) = (double) op_pk_total_size_get (pkptr) / Tr_Share->Ring->BPS;

			FOUT;
			}
		}

	/* Subqueue is empty or we couldn't access the head packet.	*/
	/* Install null values into the state variables.			*/
	(*(Tr_Share->Pm_Ptr)) = -1;
	(*(Tr_Share->PDU_Xmt_Time_Ptr)) = -1.0;

	FOUT;
	}

static void
tr_llc_interface_load_stat_update (double bit_load)
	{
	/* The bits/sec or packets/sec statistics are recorded in		*/
	/* bits and packets, and then the OPNET statistic "capture		*/
	/* mode" is used to obtain a bucketized sum over time.			*/
	/* Record extra 0.0 data-points to enable proper computation of	*/
	/* the "sum/time" based statistics.								*/
	FIN (tr_llc_interface_load_stat_update (double bit_load));

	/* Record bit and bits/sec statistics.							*/
	op_stat_write (bit_load_handle, bit_load);
	op_stat_write (bit_sec_load_handle, bit_load);
	op_stat_write (bit_sec_load_handle, 0.0);

	/* Record packet and packets/sec statistics.					*/
	op_stat_write (packet_load_handle, 1.0);
	op_stat_write (packet_sec_load_handle, 1.0);
	op_stat_write (packet_sec_load_handle, 0.0);

	FOUT;
	}


static void
tr_llc_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (tr_llc_error (msg0, msg1, msg2));

	op_sim_end ("Error in token ring LLC interface model (tr_llc_interface_v2):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
tr_llc_warn (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print a warning message and resume. **/
	FIN (tr_llc_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from token ring LLC interface model (tr_llc_interface_v2):",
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
	void tr_llc_interface_v2 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_tr_llc_interface_v2_init (int * init_block_ptr);
	void _op_tr_llc_interface_v2_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_tr_llc_interface_v2_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_tr_llc_interface_v2_alloc (VosT_Obtype, int);
	void _op_tr_llc_interface_v2_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
tr_llc_interface_v2 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (tr_llc_interface_v2 ());

		{
		/* Temporary Variables */
		/* Packet format to know if we need to encapsulate	*/
		/* a incoming frame (BPDU or data packets).			*/
		char		pk_format [255];
		
		/* Pointer to the packet that represents the LLC PDU. */
		Packet*		pdu_pkt_ptr;
		
		/* Pointer to the packet that represents the MAC frame. */
		Packet*		mac_frame_ptr;
		
		/* Temporary event handle for error checking. */
		Evhandle	evh;
		
		/* Number of bits to be transmitted. */
		double		bit_load = 0.0;
		
		/* Current simulation time. */
		double		current_time;
		
		/* Current interrupt type.	*/
		int			intrpt_type;
		
		
		/* End of Temporary Variables */


		FSM_ENTER ("tr_llc_interface_v2")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "tr_llc_interface_v2 [init enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [init enter execs]", state0_enter_exec)
				{
				/* Obtain memory shared with parent -- passed in by parent	*/
				/* at process creation time.								*/
				Tr_Share = (TrT_Share *) op_pro_parmem_access ();
				if (Tr_Share == OPC_NIL)
					{
					tr_llc_error ("Unable to get shared memory block from parent.", OPC_NIL, OPC_NIL);
					}
				
				/* Register statistic handles.								*/
				packet_load_handle     = op_stat_reg ("Token Ring.Load (packets)",     OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				bit_load_handle        = op_stat_reg ("Token Ring.Load (bits)",        OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				packet_sec_load_handle = op_stat_reg ("Token Ring.Load (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				bit_sec_load_handle    = op_stat_reg ("Token Ring.Load (bits/sec)",    OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/* Indicate thatthe channel is free.						*/
				txn_channel_idle_time = 0.0;
				
				/*Determine if the model is to make use of the transmission	*/
				/* acceleration mechanism. If yes, packet will be delivered	*/
				/* to the destination mac directly without going through	*/
				/* the pipeline stages.										*/
				if (Tx_efficiency_read == OPC_FALSE)
					{
					tr_sim_eff_mode		= tr_sim_eff_mode_determine ();
					Tr_Tx_Accelerate	= (tr_sim_eff_mode == TrC_Trans_Efficiency) ? 1 :0;
				
					Tx_efficiency_read = OPC_TRUE;
					}
				
				/* Obtain destination object and stream information to		*/
				/* deliver packets, if operating in "switched" mode with	*/
				/* transmission efficiency enabled.							*/
				if ((Tr_Tx_Accelerate == 1) && (Tr_Share->mac_op_mode == TrC_Mac_Switched))
					{
					oms_tan_destination_info_obtain (Tr_Share->mac_objid, OMSC_TAN_STRM_INVALID, &dest_mac_objid, &dest_strm_index);
					}
				
				/* If we are spawned as a result of a stream interrupt from	*/
				/* higher layer rather than a self interrupt of the MAC		*/
				/* process model, then redeliver the packet to ourselves	*/
				/* for its proper processing.								*/
				if (op_intrpt_type () == OPC_INTRPT_STRM)
					{
					op_ici_install (op_intrpt_ici ());
					op_pk_deliver (op_pk_get (op_intrpt_strm ()), op_id_self (), op_intrpt_strm ());
					op_ici_install (OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "tr_llc_interface_v2 [init exit execs]")


			/** state (init) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (SHARED_MODE)
			FSM_TEST_COND (SWITCHED_MODE)
			FSM_TEST_LOGIC ("init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "SHARED_MODE", "", "init", "shared", "tr_1", "tr_llc_interface_v2 [init -> shared : SHARED_MODE / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "SWITCHED_MODE", "", "init", "switched", "tr_19", "tr_llc_interface_v2 [init -> switched : SWITCHED_MODE / ]")
				}
				/*---------------------------------------------------------*/



			/** state (shared) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "shared", state1_enter_exec, "tr_llc_interface_v2 [shared enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [shared enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"tr_llc_interface_v2")


			/** state (shared) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "shared", "tr_llc_interface_v2 [shared exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [shared exit execs]", state1_exit_exec)
				{
				/* Get the incoming higher layer frame.				*/
				pdu_pkt_ptr = op_pk_get (op_intrpt_strm ());
				if (pdu_pkt_ptr == OPC_NIL)
					{
					tr_llc_error ("Unable to get incoming LLC frame.", OPC_NIL, OPC_NIL); 
					}
				
				/* Increment the total number of outstanding	*/
				/* packets that need to be transmitted.			*/
				tr_total_packets_in_system++;
				
				/* Calculate and update load statistics.			*/
				bit_load = (double) op_pk_total_size_get (pdu_pkt_ptr);
				tr_llc_interface_load_stat_update (bit_load);
				
				/* BPDU packets need to be encapsulated before being	*/
				/* sent to higher layers. They are two types of BPDU	*/
				/* packets: bpdu_format and tcn_bpdu. Also				*/
				/* non-token-ring packets within a multi-protocol		*/
				/* switch need to be encapsulated.						*/
				
				op_pk_format (pdu_pkt_ptr, pk_format);
				
				/* Handle the incoming frame depending upon the		*/
				/* operational mode of this MAC.					*/
				if ((!Tr_Share->bridge_port) || (strcmp (pk_format, "bpdu_format") == 0) ||
					(strcmp (pk_format, "tcn_bpdu") == 0) || (strcmp (pk_format, "tr_mac_fr") != 0))
					{
					/* This token ring MAC performs encapsulation	*/
					/* and decapsulation functions.					*/
					
					/* Create a MAC frame to be used to carry the	*/
					/* LLC layer data.								*/
					mac_frame_ptr = op_pk_create_fmt ("tr_mac_fr");
					if (mac_frame_ptr == OPC_NIL)
						{
						tr_llc_error ("Unable to create MAC frame.", OPC_NIL, OPC_NIL);
						}
				
					/*	Call function to handle incoming packet.	*/
					tr_llc_encap_mode_pk_arrival_handle (mac_frame_ptr, pdu_pkt_ptr);
					}
				else
					{
					/* No encapsulation is to be performed.			*/
					mac_frame_ptr = pdu_pkt_ptr;
				
					/* Update the source address so that the packet	*/
					/* gets evetually stripped off the ring.		*/
					op_pk_nfd_set (mac_frame_ptr, "src_addr", Tr_Share->My_Address);
				
					/* Set the ID of the MAC in the packet field.	*/
					op_pk_nfd_set (mac_frame_ptr, "last_sent_MAC_ID", Tr_Share->mac_objid);
					}
				
				/* Put the frame at the end of the queue.			*/
				if (op_subq_pk_insert (0, mac_frame_ptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
					{
					tr_llc_warn ("Unable to insert outgoing frame into queue.",
						"Discarding this frame and resuming.", OPC_NIL);
				
					/* Generate a log message notifying the loss of	*/
					/* data due to limited buffer capacity.			*/
					tr_notif_pkt_insertion_log_write ();
				
					op_pk_destroy (mac_frame_ptr);
					}
				else
					{
					/* Frame was successfully enqueued.  If it is now at the head of	*/
					/* the queue, install some of its attributes in state variables.	*/
					if (op_subq_stat (0, OPC_QSTAT_PKSIZE) == 1.0)
						tr_install_new_PDU_attrs ();
				
				    /* Start measuring service start time if no one else is measuring.  */
					tr_start_measuring_mac_delay ();
				
					/* If the token is now blocked due to the acceleration mechanism, 	*/
					/* and no other stations have yet requested that the token be		*/
					/* reinjected into the ring, do so now. 							*/
					if (Tr_Share->Ring->Tk_Block_Base_Station != -1 &&
						Tr_Share->Ring->Tk_Blocked == 0)
						{
						/* Reinjection is done by means of a remote interrupt to	*/
						/* the station at which the token was last blocked. 		*/ 
						evh = op_intrpt_schedule_remote (op_sim_time (), TRC_FORWARD_TOKEN, 
							Tr_Share->Ring->Address_Table [Tr_Share->Ring->Tk_Block_Base_Station - Tr_Share->Ring->Min_Address]);
						if (op_ev_valid (evh) == OPC_FALSE)
							{
							tr_llc_error ("Unable to schedule token reinjection.",
								OPC_NIL, OPC_NIL);
							}
						}
				
					/* Increase Tk_Blocked, the variable that holds the number of	*/
					/* unsent packets on the ring.  This is for token acceleration.	*/
					Tr_Share->Ring->Tk_Blocked ++;
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (shared) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "shared", "shared", "tr_2", "tr_llc_interface_v2 [shared -> shared : default / ]")
				/*---------------------------------------------------------*/



			/** state (switched) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "switched", state2_enter_exec, "tr_llc_interface_v2 [switched enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [switched enter execs]", state2_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"tr_llc_interface_v2")


			/** state (switched) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "switched", "tr_llc_interface_v2 [switched exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [switched exit execs]", state2_exit_exec)
				{
				/*	Obtain the interrupt type.	*/
				intrpt_type = op_intrpt_type ();
				
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (switched) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [switched trans conditions]", state2_trans_conds)
			FSM_INIT_COND (PKT_ARRIVAL)
			FSM_TEST_COND (TXN_END)
			FSM_TEST_LOGIC ("switched")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "PKT_ARRIVAL", "", "switched", "pkt_arr", "tr_23", "tr_llc_interface_v2 [switched -> pkt_arr : PKT_ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "TXN_END", "", "switched", "txn_end", "tr_27", "tr_llc_interface_v2 [switched -> txn_end : TXN_END / ]")
				}
				/*---------------------------------------------------------*/



			/** state (pkt_arr) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "pkt_arr", state3_enter_exec, "tr_llc_interface_v2 [pkt_arr enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [pkt_arr enter execs]", state3_enter_exec)
				{
				/* Get the incoming higher layer frame.				*/
				pdu_pkt_ptr = op_pk_get (op_intrpt_strm ());
				if (pdu_pkt_ptr == OPC_NIL)
					{
					tr_llc_error ("Unable to get incoming LLC frame.", OPC_NIL, OPC_NIL); 
					}
				
				/* Calculate and update load statistics.			*/
				bit_load = (double) op_pk_total_size_get (pdu_pkt_ptr);
				tr_llc_interface_load_stat_update (bit_load);
				
				/* Handle the incoming frame depending upon the		*/
				/* operational mode of this MAC.					*/
				
				/* BPDU packets need to be encapsulated before being	*/
				/* sent to higher layers. They are two types of BPDU	*/
				/* packets: bpdu_format and tcn_bpdu. Also				*/
				/* non token-ring packets within a multi-protocol		*/
				/* switch need to be encapsulated.						*/
				op_pk_format (pdu_pkt_ptr, pk_format);
				if (strcmp (pk_format, "tr_mac_fr") != 0)
					{
					/* This token ring MAC performs encapsulation	*/
					/* and decapsulation functions.					*/
				
					/* Create a MAC frame to be used to carry the	*/
					/* LLC layer data.								*/
					mac_frame_ptr = op_pk_create_fmt ("tr_mac_fr");
					if (mac_frame_ptr == OPC_NIL)
						{
						tr_llc_error ("Unable to create MAC frame.", OPC_NIL, OPC_NIL);
						}
				
					/*	Call function to handle incoming packet.	*/
					tr_llc_encap_mode_pk_arrival_handle (mac_frame_ptr, pdu_pkt_ptr);
					}
				else
					{
					/* No encapsulation is to be performed.			*/
					mac_frame_ptr = pdu_pkt_ptr;
				
					/* Set the ID of the MAC in the packet field.	*/
					op_pk_nfd_set (mac_frame_ptr, "last_sent_MAC_ID", Tr_Share->mac_objid);
					}
				
				/* Obtain the current simulation time.				*/
				current_time = op_sim_time ();
				
				/* Is the first packet in the queue? If yes, then	*/
				/* we can directly send the packet out.				*/	
				if (op_q_empty () == OPC_TRUE)
					{
					if (current_time >= txn_channel_idle_time)
						{
						/* Send the packet and compute the time at	*/
						/* which the transmitter would again be		*/
						/* free to transmit another frame.			*/
						tr_switched_mode_pkt_send (mac_frame_ptr);
						}
					else
						{
						/* Queue the current frame.					*/
						if (op_subq_pk_insert (0, mac_frame_ptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
							{
							tr_llc_warn ("Unable to insert outgoing frame into queue.",
								"Discarding this frame and resuming.", OPC_NIL);
				
							/* Generate a log message notifying  	*/
							/* loss of data due to limited buffer	*/
							/* capacity.							*/
							tr_notif_pkt_insertion_log_write ();
							
							op_pk_destroy (mac_frame_ptr);
							}
				
						/* Schedule an interupt when the channel	*/
						/* becomes idle after transmitting the		*/
						/* previous frame.							*/
						txn_channel_idle_time_evh = op_intrpt_schedule_self (txn_channel_idle_time, TXN_END_TIME);
						}
					}
				else
					{
					/* Queue the current frame.						*/
					if (op_subq_pk_insert (0, mac_frame_ptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
						{
						tr_llc_warn ("Unable to insert outgoing frame into queue.",
							"Discarding this frame and resuming.", OPC_NIL);
				
						/* Generate a log message notifying loss of	*/
						/* data due to limited buffer capacity.		*/
						tr_notif_pkt_insertion_log_write ();
				
						op_pk_destroy (mac_frame_ptr);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (pkt_arr) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "pkt_arr", "tr_llc_interface_v2 [pkt_arr exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [pkt_arr exit execs]", state3_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (pkt_arr) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "pkt_arr", "switched", "tr_25", "tr_llc_interface_v2 [pkt_arr -> switched : default / ]")
				/*---------------------------------------------------------*/



			/** state (txn_end) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "txn_end", state4_enter_exec, "tr_llc_interface_v2 [txn_end enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_llc_interface_v2 [txn_end enter execs]", state4_enter_exec)
				{
				/* Indicates that there is atleast one frame in	*/
				/* MAC queue awaiting transmission.				*/
				mac_frame_ptr = op_subq_pk_remove (0, OPC_QPOS_HEAD);
					
				/* Send the packet and compute the time at		*/
				/* which the transmitter would again be free	*/
				/* to transmit another frame.					*/
				tr_switched_mode_pkt_send (mac_frame_ptr);
				
				/* Schedule an interupt when the channel		*/
				/* becomes idle after transmitting the previous	*/
				/* frame.										*/
				if (op_q_empty () != OPC_TRUE)
					{
					op_intrpt_schedule_self (txn_channel_idle_time, TXN_END_TIME);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (txn_end) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "txn_end", "tr_llc_interface_v2 [txn_end exit execs]")


			/** state (txn_end) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "txn_end", "switched", "tr_29", "tr_llc_interface_v2 [txn_end -> switched : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"tr_llc_interface_v2")
		}
	}




void
_op_tr_llc_interface_v2_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_tr_llc_interface_v2_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_tr_llc_interface_v2_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_tr_llc_interface_v2_svar function. */
#undef Tr_Share
#undef packet_load_handle
#undef bit_load_handle
#undef packet_sec_load_handle
#undef bit_sec_load_handle
#undef comp_ind_handle
#undef txn_channel_idle_time
#undef txn_channel_idle_time_evh
#undef tr_sim_eff_mode
#undef dest_mac_objid
#undef dest_strm_index

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_tr_llc_interface_v2_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_tr_llc_interface_v2_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (tr_llc_interface_v2)",
		sizeof (tr_llc_interface_v2_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_tr_llc_interface_v2_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	tr_llc_interface_v2_state * ptr;
	FIN_MT (_op_tr_llc_interface_v2_alloc (obtype))

	ptr = (tr_llc_interface_v2_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "tr_llc_interface_v2 [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_tr_llc_interface_v2_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	tr_llc_interface_v2_state		*prs_ptr;

	FIN_MT (_op_tr_llc_interface_v2_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (tr_llc_interface_v2_state *)gen_ptr;

	if (strcmp ("Tr_Share" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->Tr_Share);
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
	if (strcmp ("comp_ind_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->comp_ind_handle);
		FOUT
		}
	if (strcmp ("txn_channel_idle_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->txn_channel_idle_time);
		FOUT
		}
	if (strcmp ("txn_channel_idle_time_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->txn_channel_idle_time_evh);
		FOUT
		}
	if (strcmp ("tr_sim_eff_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_sim_eff_mode);
		FOUT
		}
	if (strcmp ("dest_mac_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_mac_objid);
		FOUT
		}
	if (strcmp ("dest_strm_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dest_strm_index);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

