/* PROVENANCE: the reference's own process model fc/fc_mac.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m fc_mac -mod_dirs C:\Users\Docker\nlgen_pr
 * (70800 bytes, 2062 lines as generated; sha256 e000c7717f74921501e8a0f90c8566cd3d946d0299a6588419a1c684179df763).
 * The installation ships this model as a .pr.m only. Manifest row: model `fc_mac` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: fc_mac.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char fc_mac_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA2F 6B2AFA2F 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/******	HEADER FILES	******/
#include "fc.h"
#include "fc_supp.h"
#include "fc_packet.h"
#include "oms_tan.h"
#include "oms_buffer_bgutil.h"

/******	STATE TRANSITIONS	******/
#define PKT_FROM_ARM			((intrpt_type	==	OPC_INTRPT_STRM) && (intrpt_strm	==	sv_instrm_from_arm))
#define PKT_FROM_RX				((intrpt_type	==	OPC_INTRPT_STRM) && (intrpt_strm    ==	sv_instrm_from_rx))
#define HUB_PORT				(sv_port_type	==	FcC_Port_Type_Hub_Port)
#define LOOP_PORT				((sv_port_type	==	FcC_Port_Type_NL)|| (sv_port_type	== 	FcC_Port_Type_FL))
#define PACKET_SEND				((intrpt_type	==	OPC_INTRPT_SELF) && \
								 (intrpt_code   ==  FcC_Pr_Intrpt_Type_Tx_Free_To_Send))


/******	FUNCTION DECLARATIONS	******/
static void			fc_mac_check_packet_from_ul_reception_validity 		(Boolean my_packet, Boolean data_frame, Boolean pkt_from_outside_loop);
static void			fc_mac_check_packet_from_link_reception_validity 	(Boolean my_packet, Boolean token_packet);
static void			fc_mac_pk_format									(Packet* pkptr, char* pk_format);
static void			fc_mac_get_link_data_rate 							(void);
static void         fc_mac_encap_and_send_packet                        (Packet* pkptr);
static void			fc_mac_schedule_packet_send 						(Packet* pkptr);	
static void			fc_mac_send_packet									(Packet* pkptr, double bgutil_delay);	
static void			fc_mac_create_buffer								(void);
static void			fc_mac_enqueue_packet								(OmsT_Buffer_Bgutil_Handle buf_hndl, Packet* pkptr);
static Boolean		fc_mac_is_packet_ack 								(Packet* pkptr);
static void			fc_mac_send_token_to_gain_access 					(void);
static void			fc_mac_trace_print 									(const char* trace_msg);
static void			fc_mac_error										(const char* error_msg);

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
	Objid	                  		sv_mac_objid                                    ;
	int	                    		sv_instrm_from_arm                              ;
	int	                    		sv_instrm_from_rx                               ;
	int	                    		sv_outstrm_to_arm                               ;
	int	                    		sv_outstrm_to_tx                                ;
	FcT_Port_Address	       		sv_port_address                                 ;
	Objid	                  		sv_node_objid                                   ;
	FcT_Port_Type	          		sv_port_type                                    ;
	Boolean	                		access_to_loop                                  ;
	Stathandle	             		bits_recv_shndl                                 ;
	Stathandle	             		bits_sent_shndl                                 ;
	Stathandle	             		bits_fwd_shndl                                  ;
	Evhandle	               		self_intrpt_hndl                                ;
	Boolean	                		pending_request                                 ;	/* Boolean to check if this node already has a pending req  */
	                        		                                                	/* to gain access to the loop or not                        */
	double	                 		data_rate                                       ;	/* Data Rate of the connecting link  */
	OmsT_Buffer_Bgutil_Pool_Handle			mac_buffer_pool                                 ;	/* MAC buffer pool which contains queue for packets           */
	                        		                                                	/* which need to be sent out and also queue for pkts in case  */
	                        		                                                	/* the node does not have access to the loop                  */
	OmsT_Buffer_Bgutil_Handle			mac_buffer                                      ;	/* Queue where the pkts which need to be send, are queued  */
	OmsT_Buffer_Bgutil_Handle			loop_buffer                                     ;	/* Queue where packets which are waiting for access to the loop are  */
	                        		                                                	/* buffered                                                          */
	Boolean	                		tx_free_to_send                                 ;	/* Boolean which determines if the Tx is free to send or not  */
	Boolean	                		data_to_send                                    ;	/* This is set to TRUE whenever we receive a packet from ARM and  */
	                        		                                                	/* is set to FALSE whenever the mac_buffer is empty               */
	Boolean	                		access_bit                                      ;	/* This is set to TRUE when we receive an access token and is  */
	                        		                                                	/* set to FALSE when we have gained access to the loop         */
	Boolean	                		last_pkt_conn_class1                            ;	/* This is set to TRUE if the last packet sent is Connect Class1.   */
	                        		                                                	/* In this case, the access to the loop will not be given when the  */
	                        		                                                	/* mac buffer is empty because more packets will be received only   */
	                        		                                                	/* when the ACK for this is received.                               */
	Boolean	                		trace_active                                    ;
	Log_Handle	             		log_hndl                                        ;
	OmsT_Buffer_Stats	      		stat_array                                      ;	/* Array to hold the buffer stats for the mac layer.  */
	} fc_mac_state;

#define sv_mac_objid            		op_sv_ptr->sv_mac_objid
#define sv_instrm_from_arm      		op_sv_ptr->sv_instrm_from_arm
#define sv_instrm_from_rx       		op_sv_ptr->sv_instrm_from_rx
#define sv_outstrm_to_arm       		op_sv_ptr->sv_outstrm_to_arm
#define sv_outstrm_to_tx        		op_sv_ptr->sv_outstrm_to_tx
#define sv_port_address         		op_sv_ptr->sv_port_address
#define sv_node_objid           		op_sv_ptr->sv_node_objid
#define sv_port_type            		op_sv_ptr->sv_port_type
#define access_to_loop          		op_sv_ptr->access_to_loop
#define bits_recv_shndl         		op_sv_ptr->bits_recv_shndl
#define bits_sent_shndl         		op_sv_ptr->bits_sent_shndl
#define bits_fwd_shndl          		op_sv_ptr->bits_fwd_shndl
#define self_intrpt_hndl        		op_sv_ptr->self_intrpt_hndl
#define pending_request         		op_sv_ptr->pending_request
#define data_rate               		op_sv_ptr->data_rate
#define mac_buffer_pool         		op_sv_ptr->mac_buffer_pool
#define mac_buffer              		op_sv_ptr->mac_buffer
#define loop_buffer             		op_sv_ptr->loop_buffer
#define tx_free_to_send         		op_sv_ptr->tx_free_to_send
#define data_to_send            		op_sv_ptr->data_to_send
#define access_bit              		op_sv_ptr->access_bit
#define last_pkt_conn_class1    		op_sv_ptr->last_pkt_conn_class1
#define trace_active            		op_sv_ptr->trace_active
#define log_hndl                		op_sv_ptr->log_hndl
#define stat_array              		op_sv_ptr->stat_array

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	fc_mac_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((fc_mac_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
fc_mac_initialize (void)
	{
	FcT_Intf_Cache_Entry*	entry_ptr				=	OPC_NIL;
	List*					link_iface_table_ptr	=	OPC_NIL;
	
	/** This function determines the port address and the 	**/
	/** port type and store the information into state vars	**/
	FIN (fc_mac_initialize (void));
	
	/* Determine the address of the port					*/
	entry_ptr = (FcT_Intf_Cache_Entry*) fc_supp_get_entry_from_global_cache (sv_mac_objid);
	
	/* Set the address 		 	              				*/
	if (entry_ptr != OPC_NIL)	
		sv_port_address = entry_ptr->port_address;
	
	/* Get the port type									*/	
	link_iface_table_ptr = fc_supp_link_iface_table_get (sv_node_objid);	
	fc_supp_get_intf_info_from_table (link_iface_table_ptr, sv_mac_objid, OPC_NIL, OPC_NIL, &sv_port_type);

	/* Get the data rate of the connecting link. This will 	*/
	/* be used to schedule the sending of the packets		*/
	fc_mac_get_link_data_rate ();
	
	/* Create the buffers for storing the data packets		*/
	fc_mac_create_buffer ();
	
	/* Register the stats									*/
	bits_recv_shndl		=	op_stat_reg ("Fibre Channel MAC.Traffic Received (bits/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	bits_sent_shndl		=	op_stat_reg ("Fibre Channel MAC.Traffic Sent (bits/sec)",	 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	bits_fwd_shndl		=	op_stat_reg ("Fibre Channel MAC.Traffic Forwarded (bits/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	
	tx_free_to_send 	=	OPC_TRUE;
	
	log_hndl = op_prg_log_handle_create (OpC_Log_Category_Protocol, "FC", "Mac", 1000);
	
	FOUT;
	}

static void
fc_mac_check_packet_from_ul_reception_validity (Boolean my_packet, Boolean data_frame, Boolean pkt_from_outside_loop)
	{	
	FIN (fc_mac_check_packet_from_ul_reception_validity (Boolean my_packet, Boolean data_frame));
	
	/* Make sure that we do not run into any error conditions	*/
	/* as mentioned. Make the check one by one					*/
	switch (sv_port_type)
		{
		case FcC_Port_Type_N:
			{
			if (!my_packet && !data_frame)
				fc_mac_error ("N port has received a link control frame of another node from ARM");
			break;
			}
		
		case FcC_Port_Type_NL:
			{
			if (!my_packet)
				fc_mac_error ("NL Port has received a data / link control frame from another node from ARM");
			break;
			}
		
		case FcC_Port_Type_FL:
			{
			if (!my_packet && !pkt_from_outside_loop)
				fc_mac_error ("FL Port has received a data / link control frame belonging to this loop from ARM");
			break;
			}
			
		case FcC_Port_Type_Hub_Port:
			{
			if (my_packet)
				fc_mac_error ("Hub MAC has received a packet generated by itself. This cannot happen");
			break;
			}
		
		default:
			break;
		}
	
	FOUT;
	}

static void
fc_mac_check_packet_from_link_reception_validity (Boolean my_packet, Boolean token_packet)
	{	
	FIN (fc_mac_check_packet_from_link_reception_validity (Boolean my_packet, Boolean token_packet));
	
	/* Make sure that we do not run into any error conditions	*/
	/* as mentioned. Make the check one by one					*/
	switch (sv_port_type)
		{
		case FcC_Port_Type_N:
			{
			if (!my_packet)
				fc_mac_error ("N port has received a pkt with diff. address from the network");
			
			if (token_packet)
				fc_mac_error ("N port has received a token from the network");
			
			break;
			}
		
		case FcC_Port_Type_F:
			{
			if (token_packet)
				fc_mac_error ("F port has received a token from the network");
			
			break;
			}
		
		case FcC_Port_Type_E:
			{
			if (token_packet)
				fc_mac_error ("E port has received a token from the network");
			
			break;
			}
			
		case FcC_Port_Type_Hub_Port:
			{
			if (my_packet)
				fc_mac_error ("Hub MAC has received a packet for itself. This cannot happen");
			break;
			}
		
		default:
			break;
		}
	
	FOUT;
	}

static void
fc_mac_pk_format (Packet* pkptr, char* pk_format)
	{
	/** This function determines the type of format of 	**/
	/** the packet and returns it.						**/
	FIN (fc_mac_pk_format (Packet* pkptr, char* pk_format));
	
	op_pk_format (pkptr, pk_format);
	
	FOUT;
	}

static void
fc_mac_get_link_data_rate (void)
	{
	Objid			temp_objid	= 	OPC_OBJID_INVALID;
	Objid			link_objid	= 	OPC_OBJID_INVALID;
	char			trace_msg [1024];
	
	/** This function gets the data rate of the link	**/
	/** This is used to schedule the transmission of 	**/
	/** the packets										**/
	FIN (fc_mac_get_link_data_rate (void));
	
	/* Get the object ID of the transmitter				*/
	temp_objid	= 	fc_supp_get_object_id (sv_mac_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_XMIT, 0);
	
	/* Get the objid of the link						*/
	link_objid	= 	fc_supp_get_object_id (temp_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
	
	/* Read the data rate from the attribute			*/		
	op_ima_obj_attr_get (link_objid, "data rate", &data_rate);

	if (trace_active)
		{
		sprintf (trace_msg, "Data Rate of the link: %.2f", data_rate);
		fc_mac_trace_print (trace_msg);
		}
	
	FOUT;
	}

static void
fc_mac_create_buffer (void)
	{
	OmsT_Buffer_Create	status;
	int					buffer_cap_bytes =	0;
	double				buffer_cap_bytes_dbl = 0.0;
	int					i				=	0;
	const char *		stat_names [OmsC_Buffer_Stat_Number] =
		{
		"Fibre Channel MAC.Buffer Overflows",
		"Fibre Channel MAC.Buffer Free Size (bytes)",
		"", /* ignored */
		"Fibre Channel MAC.Buffer Queue Size (bytes)",
		"Fibre Channel MAC.Buffer Queue Size (packets)",
		"Fibre Channel MAC.Buffer Queue Size (incoming bytes)",
		"Fibre Channel MAC.Buffer Queue Size (incoming packets)",
		"Fibre Channel MAC.Buffer Queuing Delay",
		"", /* delay variation ignored */			
		};
	
	/** This function creates the mac buffer pool	**/
	/** and the corresponding queues within it		**/
	FIN (fc_mac_create_buffer (void));
	
	/* Buffer capacity has a limit only in case 	*/
	/* this port belongs to a switch. This limit is	*/
	/* enforced onluy in terms of number of bytes	*/
	if ((sv_port_type == FcC_Port_Type_F) ||
		(sv_port_type == FcC_Port_Type_FL)||
		(sv_port_type == FcC_Port_Type_E))
		{
		op_ima_obj_attr_get (sv_mac_objid, "Buffer Capacity", &buffer_cap_bytes_dbl);
		buffer_cap_bytes = (int) buffer_cap_bytes_dbl;
		}
		
	else
		buffer_cap_bytes = OPC_INT_INFINITY;
	
	
	/* All stats but free size in packets (since no upper limit) */
	
	for (i = 0; i < OmsC_Buffer_Stat_Number; i++)
		{
		if (stat_names [i][0] == '\0')
    		stat_array [i].used = OPC_FALSE;
		else
			{
    		stat_array [i].used = OPC_TRUE;
	    	stat_array [i].shandle = op_stat_reg (stat_names [i], 
				OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
			}
		}
	
	/* Create the mac buffer pool					*/
	mac_buffer_pool = oms_buffer_bgutil_pool_create (
		buffer_cap_bytes,	/* number of bytes */
		OPC_INT_INFINITY,	/* number of packets */
		&stat_array, "FC Mac Buffer Pool", OPC_NIL, &status);
	
	if (mac_buffer_pool == OPC_NIL)
		{
		/* Something went wrong, report and terminate */
		switch (status)
			{
			case OmsC_Buffer_Create_Invalid_Byte_Size:
				op_sim_end (
					"Unable to create FC shared memory pool due to an invalid byte size", 
					"", "", "");
				break;
			case OmsC_Buffer_Create_Invalid_Packet_Size:
				op_sim_end (
					"Unable to create FC shared memory pool due to an invalid packet size", 
					"", "", "");
				break;
			case OmsC_Buffer_Create_Memory_Alloc_Failed:
				op_sim_end (
					"Unable to create FC shared memory pool due to an internal memory allocation failure", 
					"", "", "");
				break;
			default:
				break;				
			}
		}
	
	
	/* Create the queues within the pool			*/
	mac_buffer = oms_buffer_bgutil_create (mac_buffer_pool,
		OmsC_Buffer_Parent_Limit, OmsC_Buffer_Parent_Limit,
		OPC_TRUE, data_rate, OPC_FALSE,
		&stat_array, "FC Mac Buffer", OPC_NIL, /* No user data */
		&status);
	
	oms_buffer_bgutil_outgoing_flow_control (mac_buffer, OPC_FALSE);
	
	if (mac_buffer == OPC_NIL)
		fc_mac_error ("Unable to create FC Mac memory buffer.");
	
	/* Create another buffer for the Loop packets if 	*/
	/* they need to be stored							*/
	if ((sv_port_type == FcC_Port_Type_NL) || (sv_port_type == FcC_Port_Type_FL))
		{
		loop_buffer = oms_buffer_bgutil_create (mac_buffer_pool,
			OmsC_Buffer_Parent_Limit, OmsC_Buffer_Parent_Limit,
			OPC_FALSE, 0.0, OPC_FALSE,
			OPC_NIL, "FC Loop Buffer", OPC_NIL, /* No user data */
			&status);
		
		oms_buffer_bgutil_outgoing_flow_control (loop_buffer, OPC_FALSE);
		
		if (loop_buffer == OPC_NIL)
			fc_mac_error ("Unable to create FC Mac Loop memory buffer.");
		}
	
	FOUT;
	}

static void
fc_mac_encap_and_send_packet (Packet* pkt_to_send_ptr)
	{
	OpT_Packet_Size		pkt_size = 0;
	char				pk_format [1024];
	char				msg	[1024];
	Packet*				mac_pkt = OPC_NIL;
	
	/** This function checks the format of the packet and	**/
	/** encaps it if required and then sends it.			**/
	FIN (fc_mac_encap_and_send_packet (Packet* pkt_to_send_ptr));
	
	/* We need to do the following to the packet before we can send it				*/
	/* 1. Encapsulate the packet with the idle words wrapped around it. This		*/
	/*    is done because the protocol defines that there should be atleast 6 idle	*/
	/*    words between 2 frames for an N/NL port and 2 preceding idle words in case*/
	/* 	  of F/FL ports. We are not sending these idle words (4 bytes) separately  	*/
	/*	  because of making the simulation more efficient but are taking into 		*/
	/*	  account the delay and throughput effects of these idle packets. If this	*/
	/*	  packet is a fc_signal then we do not need to this.						*/
	/* 2. We need to rest the size of the entire packet that is sent according to 	*/
	/*    the 8b/10b encoding scheme.												*/
	
	/* Get the format of the packet													*/
	fc_mac_pk_format (pkt_to_send_ptr, pk_format);
	
	if (strcmp (pk_format, "fc_signal") == 0)
		{
		fc_mac_trace_print ("Schedule sending an Signal Frame on the network");
		
		/* This is a fc_signal packet												*/
		mac_pkt = pkt_to_send_ptr;
		}
	else if (strcmp (pk_format, "fc_al_token") == 0)
		{
		fc_mac_trace_print ("Schedule sending a Token on the network");
		
		/* This is a fc_signal packet												*/
		mac_pkt = pkt_to_send_ptr;
		}
	else
		{
		if ((sv_port_type == FcC_Port_Type_N) || (sv_port_type == FcC_Port_Type_NL))
			/* Encapsulate the packet in the Node_MAC Frame							*/
			mac_pkt = op_pk_create_fmt ("fc_node_mac_frame");
		else
			/* Encapsulate the packet in the Fabric_MAC Frame						*/
			mac_pkt = op_pk_create_fmt ("fc_fabric_mac_frame");
		
		fc_mac_trace_print ("Schedule sending an FC Frame on the network");
		
		op_pk_nfd_set (mac_pkt, "FC_Frame", pkt_to_send_ptr);
		
		/* Set the field IDLE (IDLE packet) to be -1 indicating that loop is 		*/
		/* being used.																*/
		op_pk_nfd_set (mac_pkt, "IDLE", -1);
		}

	/* Reset the size to take into account the encoding scheme						*/
	pkt_size = op_pk_total_size_get (mac_pkt);
	op_pk_total_size_set (mac_pkt, (pkt_size * FC_MAC_ENCODING_FACTOR));
	
	/* Update the stats																*/
	pkt_size = op_pk_total_size_get (mac_pkt);
	op_stat_write (bits_sent_shndl, pkt_size);
	op_stat_write (bits_sent_shndl, 0.0);
	
	if (trace_active)
		{
		sprintf (msg, "Size: " OPC_PACKET_SIZE_FMT, pkt_size);
		fc_mac_trace_print (msg);
		}

	/* Send the packet																*/
	fc_mac_schedule_packet_send (mac_pkt);
	
	FOUT;
	}

static void
fc_mac_schedule_packet_send (Packet* pkptr)
	{
	/** This function checks to see if the tx is 	**/
	/** free to send the pkt or not. In case, it is	**/
	/** then schedule an intrpt for op_sim_time		**/	
	FIN (fc_mac_schedule_packet_send (Packet* pkptr));
	
	fc_mac_trace_print ("Inserting the packet into the mac buffer");
		
	/* Insert the packet into the buffer 		*/
	fc_mac_enqueue_packet (mac_buffer, pkptr);
	
	if (tx_free_to_send)
		{
		op_intrpt_schedule_self (op_sim_time (), FcC_Pr_Intrpt_Type_Tx_Free_To_Send);
		tx_free_to_send = OPC_FALSE;
		}
	
	FOUT;
	}

static void
fc_mac_enqueue_packet (OmsT_Buffer_Bgutil_Handle buf_hndl, Packet* pkptr)
	{
	OmsT_Buffer_Enqueue		enqueue_result;
	
	/** This function enqueus the packet into the buffer and checks if 	**/
	/** there is any over flow or not.									**/
	FIN (fc_mac_enqueue_packet (OmsT_Buffer_Bgutil_Handle buf_hndl, Packet* pkptr));
	
	enqueue_result = oms_buffer_bgutil_enqueue (buf_hndl, pkptr);
	
	switch (enqueue_result)
		{
		case OmsC_Buffer_Enqueue_Success:
				break;
		case OmsC_Buffer_Enqueue_Units_Overflow:
		case OmsC_Buffer_Enqueue_Elements_Overflow:
				{
				fc_mac_trace_print ("Packet dropped because of buffer overflow");
				op_prg_log_entry_write (log_hndl,
					"SYMPTOM(S):\n"
					" Packet dropped because of buffer overflow \n"
					"\n"
					"CAUSE(S):\n"
					" Buffer overflow.\n"
					"\n"
					"SUGGESTION(S):\n"
					" This is a normal behavior. If you don't want packet to be dropped \n"	
					" then increase the buffer size\n"	
					"\n");
	
				break;
				}
		case OmsC_Buffer_Enqueue_Insert_Criteria_Ignore:
				{
				fc_mac_trace_print ("Packet dropped because insertion criteria is not valid");
				op_prg_log_entry_write (log_hndl,
					"SYMPTOM(S):\n"
					" Packet dropped because insertion criteria is not valid \n"
					"\n"
					"CAUSE(S):\n"
					" Insertion Criteria invalid.\n"
					"\n"
					"SUGGESTION(S):\n"
					"\n");

				break;
				}
		case OmsC_Buffer_Enqueue_Null_Element:
				{
				fc_mac_trace_print ("Packet dropped because packet pointer is null");
				op_prg_log_entry_write (log_hndl,
					"SYMPTOM(S):\n"
					" Packet dropped because packet pointer is null \n"
					"\n"
					"CAUSE(S):\n"
					" Packet pointer is null.\n"
					"\n"
					"SUGGESTION(S):\n"	
					"\n");

				break;
				}
		case OmsC_Buffer_Enqueue_Null_Handle:
				{
				fc_mac_trace_print ("Packet dropped because buffer handle is null");
				op_prg_log_entry_write (log_hndl,
					"SYMPTOM(S):\n"
					" Packet dropped because buffer handle is null \n"
					"\n"
					"CAUSE(S):\n"
					" Buffer is not defined.\n"
					"\n"
					"SUGGESTION(S):\n"	
					"\n");

				break;
				}
		default:
				break;
		}
	FOUT;
	}

static void
fc_mac_send_packet (Packet* pkptr, double bgutil_delay)
	{
	OpT_Packet_Size		pkt_size	=	0;
	double				next_time_to_send = 0.0;
	double				fab_enter_time	=	0.0;
	double				curr_time	=	0.0;
	Packet*				fc_frame	=	OPC_NIL;
	Boolean				is_switch	=	OPC_FALSE;
	Boolean				is_hub		=	OPC_FALSE;
	char				trace_msg [1024];
	char				pk_format [1024];
	int					sof;
	
	/** This function sends the packet and schedules **/
	/** the self intrpt for the next packet			 **/	
	FIN (fc_mac_send_packet (Packet* pkptr, double bgutil_delay));
	
	curr_time = op_sim_time ();
	
	/* Check to see if this is a switch or a hub or an end device	*/
	if ((sv_port_type == FcC_Port_Type_F) || (sv_port_type == FcC_Port_Type_FL) || (sv_port_type == FcC_Port_Type_E))
		is_switch = OPC_TRUE;
	else if (sv_port_type == FcC_Port_Type_Hub_Port)
		is_hub = OPC_TRUE;
		
	/* If this is a hub port then since these are 		*/
	/* cut-through devices, the tx delay for DES pkts & */
	/* bgutil pkts should be zero						*/
	if (is_hub)
		bgutil_delay = 0.0;
	
	/* Check to see if the packet has not spent time	*/
	/* in the switch more than the stipulated time		*/
	if (is_switch && ((curr_time - op_pk_stamp_time_get (pkptr)) > FCC_E_D_TOV))
		{
		/* This packet has spent more time than 	*/
		/* allowed, we will discard it.				*/
		op_pk_destroy (pkptr);
		
		/* Send the next packet at this time only	*/
		op_intrpt_schedule_self ((curr_time + bgutil_delay), FcC_Pr_Intrpt_Type_Tx_Free_To_Send);
		tx_free_to_send = OPC_FALSE;
		
		fc_mac_trace_print ("Discarding a packet because of queuing delay in the switch");
		
		FOUT;
		}
		
	pkt_size = op_pk_total_size_get (pkptr);

	/* Get the format of the packet						*/
	fc_mac_pk_format (pkptr, pk_format);
	
	if ((strcmp (pk_format, "fc_signal") != 0) &&
		(strcmp (pk_format, "fc_al_token") != 0))
		{
		/* Check to see if this is a class 1 conn pkt	*/
		/* We make this check so that we do not give up	*/
		/* access to the loop after sending this pkt	*/
		
		/* Get the FC_Frame from the mac pkt			*/
		op_pk_nfd_get (pkptr, "FC_Frame", &fc_frame);
		op_pk_nfd_access (fc_frame, "SOF", &sof);
		op_pk_nfd_access (fc_frame, "FAB_TS", &fab_enter_time);
		
		if (sof == FcC_SOF_Connect_Class1)
			last_pkt_conn_class1 = OPC_TRUE;
		else
			last_pkt_conn_class1 = OPC_FALSE;
		
		/* Set the frame back							*/
		op_pk_nfd_set (pkptr, "FC_Frame", fc_frame);		
		}
	else
		{
		last_pkt_conn_class1 = OPC_FALSE;
		fab_enter_time = -1.0;
		}
	
	/* Check to see if the packet has not spent time	*/
	/* in the fabric more than the stipulated time		*/
	/* The max amount of time that the packet can spend	*/
	/* in the fabric is half of R_A value - E_D value	*/
	/* the reason why it is such because the port will 	*/
	/* start sending the data after R_A value which 	*/
	/* should be twice the time (round trip time) of 	*/
	/* the delay that it can tolerate					*/
	if (is_switch && (fab_enter_time > 0.0) && ((curr_time - fab_enter_time) > ((FCC_R_A_TOV - FCC_E_D_TOV) / 2)))
		{
		/* This packet has spent more time than 	*/
		/* allowed, we will discard it.				*/
		op_pk_destroy (pkptr);
		
		/* Send the next packet at this time only	*/
		op_intrpt_schedule_self ((curr_time + bgutil_delay), FcC_Pr_Intrpt_Type_Tx_Free_To_Send);
		tx_free_to_send = OPC_FALSE;
		
		fc_mac_trace_print ("Discarding a packet because of queuing delay in the fabric");
		
		FOUT;
		}
		
	/* Determine the time it will take to send 	*/
	/* the pkt and schedule a self intrpt after	*/
	/* that										*/
	if (is_hub)
		next_time_to_send = curr_time;
	else
		next_time_to_send = curr_time + ((double) pkt_size/data_rate) + bgutil_delay;
	
	op_intrpt_schedule_self (next_time_to_send, FcC_Pr_Intrpt_Type_Tx_Free_To_Send);
	
	if (trace_active)
		{
		sprintf (trace_msg, "Next packet to be dequeued at %.2f", next_time_to_send);
		fc_mac_trace_print (trace_msg);
		}
	
	fc_mac_trace_print ("Sending the packet out to Tx");

	op_pk_send (pkptr, sv_outstrm_to_tx);
	
	tx_free_to_send = OPC_FALSE;
	
	FOUT;
	}

static Boolean
fc_mac_is_packet_ack (Packet* pkptr)
	{
	FcT_Header_Format*	pkt_header_ptr = OPC_NIL;
	Boolean				ret_value;
	
	/** This function checks to see if the given packet is 	**/
	/** an ACK or not.										**/
	FIN (fc_arm_is_packet_ack (Packet* pkptr));
	
	op_pk_nfd_access (pkptr, "Header", &pkt_header_ptr);
	
	if ((pkt_header_ptr->r_ctl == Fc_PktC_R_CTL_Type_Link_Control) &&
		(pkt_header_ptr->param != FcC_Parameter_Data_Not_Used) &&
		(pkt_header_ptr->param != FcC_Parameter_Control_Not_Used))
		ret_value = OPC_TRUE;
	else
		ret_value = OPC_FALSE;
	
	FRET (ret_value);
	}

static void
fc_mac_send_token_to_gain_access (void)
	{
	Packet*		token_ptr = OPC_NIL;
	
	/** This function send a token to gain access to the loop **/
	FIN (fc_mac_send_token_to_gain_access (void));		

	token_ptr = op_pk_create_fmt ("fc_al_token");
	op_pk_nfd_set (token_ptr, "Access_Bit", 0);
	op_pk_nfd_set (token_ptr, "Source", sv_port_address.port_id);
	op_pk_nfd_set (token_ptr, "ALPA", sv_port_address.port_id);
	
	fc_mac_trace_print ("Sending token to gain access to the loop");
	fc_mac_encap_and_send_packet (token_ptr);
	
	FOUT;
	}

static void
fc_mac_trace_print (const char* trace_msg)
	{
	FIN (fc_mac_trace_print (const char* trace_msg));
	
	if (trace_active)
		op_prg_odb_print_major (trace_msg, OPC_NIL);
			
	FOUT;
	}


static void
fc_mac_error (const char* error_msg)
	{
	/** Print the error message and end the sim **/
	FIN (fc_mac_error (const char* error_msg));
	
	op_sim_end ("Process Model: fc_mac", error_msg, "", "");
	
	FOUT;
	}

#if 0
static void
fc_mac_log_write (char* log_msg)
	{
	/** Print the log message 					**/
	FIN (fc_mac_log_write (char* log_msg));
	
	/* Write the FC port addresses assigned, if not already written	*/
	fc_supp_write_fc_addrs_to_log ();
	
	op_prg_log_entry_write (log_hndl, "%s", log_msg);
	
	FOUT;
	}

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
	void fc_mac (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_fc_mac_init (int * init_block_ptr);
	void _op_fc_mac_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_fc_mac_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_fc_mac_alloc (VosT_Obtype, int);
	void _op_fc_mac_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
fc_mac (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (fc_mac ());

		{
		/* Temporary Variables */
		int						strm_index		=	0;
		int						temp_int		=	0;
		int						sof				=	0;
		int						port_id			=	0;
		int						alpa			=	0;
		int						source			=	0;
		Packet*					token_ptr		= 	OPC_NIL;
		Packet*					pkptr			= 	OPC_NIL;
		Packet*					mac_pkt			=	OPC_NIL;
		Packet*					fc_frame		=	OPC_NIL;
		FcT_Port_Address		pkt_source_address;
		FcT_Port_Address		pkt_dest_address;
		FcT_Header_Format*		pkt_header_ptr	=	OPC_NIL;
		Boolean					my_packet		=	OPC_FALSE;	
		Boolean					data_frame		=	OPC_FALSE;
		Boolean					pkt_from_outside_loop	=	OPC_FALSE;
		Boolean					signal_packet	=	OPC_FALSE;
		Boolean					token_packet	=	OPC_FALSE;
		Objid					temp_objid		=	OPC_OBJID_INVALID;
		int						intrpt_type		=	0;
		int						intrpt_strm		=	0;
		int						intrpt_code		=	0;
		OpT_Packet_Size			pkt_size		= 	0;
		char					pk_format [1024];
		char					msg [1024];
		double					bgutil_delay;
		OmsT_Pr_Handle			pr_handle;
		/* End of Temporary Variables */


		FSM_ENTER ("fc_mac")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "Init", "fc_mac [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("fc_mac [Init enter execs]", state0_enter_exec)
				{
				/** This is the Init state of the Fibre Channel MAC		**/
				/** We get the object ID of the module and wait for an 	**/
				/** intrpt for doing the rest of the initialization.	**/
				/** We need to wait for the link-interface table to be 	**/
				/** complete also the port address to be determined in 	**/
				/** order to proceed.									**/
				
				/* Get the object ID for this module					*/
				sv_mac_objid 	= op_id_self ();
				sv_node_objid	= op_topo_parent (sv_mac_objid);
				
				pr_handle = oms_pr_process_register (sv_node_objid, sv_mac_objid, op_pro_self (), "fc_mac");
				
				/* Determine the incoming and outgoing stream indices	*/
				
				/* Get the module id of the transmitter					*/
				temp_objid	=	op_topo_assoc (sv_mac_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_XMIT, 0);
				
				/* Determine the outgoing stream from MAC to the Tx		*/
				oms_tan_neighbor_streams_find (sv_mac_objid, temp_objid, &strm_index, &sv_outstrm_to_tx);
				
				/* Get the module id of the receiver					*/
				temp_objid	=	op_topo_assoc (sv_mac_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_RECV, 0);
				
				/* Determine the incoming stream to MAC from the Rx		*/
				oms_tan_neighbor_streams_find (sv_mac_objid, temp_objid, &sv_instrm_from_rx, &strm_index);
				
				/* Get the module id of the FC_ARM module				*/
				temp_objid	=	op_topo_assoc (sv_mac_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_QPS, 0);
				
				/* Determine the incoming and outgoing streams from ARM	*/
				oms_tan_neighbor_streams_find (sv_mac_objid, temp_objid, &sv_instrm_from_arm, &sv_outstrm_to_arm);
				
				/* Set the access to the loop variable to FALSE. This 		*/
				/* will be used in case, the port functions as a loop port	*/
				access_to_loop = OPC_FALSE;
				data_to_send   = OPC_FALSE;
				access_bit     = OPC_TRUE;
				last_pkt_conn_class1 = OPC_FALSE;
				pending_request = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"fc_mac")


			/** state (Init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "Init", "fc_mac [Init exit execs]")
				FSM_PROFILE_SECTION_IN ("fc_mac [Init exit execs]", state0_exit_exec)
				{
				/* Capture the type of interrupt into this place-holder. It is used in the	*/
				/* Header Block (HB) to define the transition out of here.					*/
				intrpt_type = op_intrpt_type ();
				
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* Determine the stream index onto which it is coming	*/
					intrpt_strm = op_intrpt_strm ();
					
					/* Do the rest of the initialization. Now that we have 	*/
					/* received a stream intrpt, the link-interface table 	*/
					/* has been built and the port addresses have been		*/
					/* assigned. We need to know the port type and the add.	*/
					fc_mac_initialize ();
					}
				else
					{
					/* MAC should not receive any other intrpt */
					fc_mac_error ("Intrpt other than stream received by MAC");
					}
				
				/* Check to see if the trace is active or not */
				if ((LTRACE_FC_MAC_ACTIVE && (sv_port_type != FcC_Port_Type_Hub_Port)) ||
					(LTRACE_FC_HUB_ACTIVE && (sv_port_type == FcC_Port_Type_Hub_Port)))
					trace_active = OPC_TRUE;
				else
					trace_active = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (Init) transition processing **/
			FSM_PROFILE_SECTION_IN ("fc_mac [Init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (PKT_FROM_RX)
			FSM_TEST_COND (PKT_FROM_ARM)
			FSM_TEST_LOGIC ("Init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "PKT_FROM_RX", "", "Init", "To_ARM", "tr_0", "fc_mac [Init -> To_ARM : PKT_FROM_RX / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "PKT_FROM_ARM", "", "Init", "To_Tx", "tr_1", "fc_mac [Init -> To_Tx : PKT_FROM_ARM / ]")
				}
				/*---------------------------------------------------------*/



			/** state (To_Tx) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "To_Tx", state1_enter_exec, "fc_mac [To_Tx enter execs]")
				FSM_PROFILE_SECTION_IN ("fc_mac [To_Tx enter execs]", state1_enter_exec)
				{
				/** The following scenarios can occur in this state			**/
				/** The packet that has been received can be of one of the 	**/
				/** the following types:									**/
				/** 1. Data frame originating from this node only			**/
				/** 2. Data frame from node other than itself. This will 	**/
				/**    be the case when the node is a switch, hub or the	**/
				/**	   node is a part of an Arbitrated Loop topology.		**/
				/** 3. Link Control Frame originating from this node only	**/
				/** 4. Link Control Frame from node other than itself. They **/
				/**    can also be an ISL (Inter-Switch Link) Frames 		**/	
				
				/** Different actions will be taken depending upon the pkt	**/
				/** that has been received and the type of the port 		**/
				/** Following lists the combinations and the req. actions	**/
				/** A) Port type == N										**/
				/** 	case 1: 											**/
				/**		case 3: Encapsulate and send the packet				**/	
				/** 	case 2: 											**/
				/** 	case 4: This is an error condition					**/
				/**															**/
				/**	B) Port Type == NL										**/
				/** 	case 1: Get access to the loop and send the packets	**/
				/**		        Till then, buffer them						**/
				/** 	case 2: 											**/
				/** 	case 4: This is an error condition. When we recv	**/
				/**				these packets from the receiver, we won't 	**/
				/**				send them to the ARM. We will simply send 	**/
				/**				them on the same interface.					**/
				/**		case 3: Encapsulate and send the packet				**/
				/**															**/
				/**	C) Port Type == F, E									**/
				/** 	case 1: 											**/
				/** 	case 2: 											**/
				/** 	case 3: 											**/
				/**		case 4: Encapsulate and send the packet				**/
				/**															**/
				/**	D) Port Type == FL										**/
				/** 	case 1: Get access to the loop and send the packets	**/
				/**		        Till then, buffer them						**/
				/** 	case 2: 											**/
				/** 	case 4: For pkts coming from outside this loop, get **/
				/**				access to the loop and send the packets.	**/
				/**		        Till then, buffer them. For packets 		**/
				/**		    	belonging to this loop, this is an error 	**/
				/** 			condition.			 						**/
				/**		case 3: Encapsulate and send the packet				**/
				/**															**/
				/**	E) Port Type == Hub_Port								**/
				/** 	case 1: 											**/
				/** 	case 3: This is an error condition 					**/
				/** 	case 2: 											**/
				/**		case 4: Fwd the packet								**/
				
				/* Get the packet											*/
				pkptr = op_pk_get (sv_instrm_from_arm);
				
				if (trace_active)
					{
					sprintf (msg, "Received a packet from the ARM module (ID: %d Size: %.2f)", (int) op_pk_id (pkptr), (double) op_pk_total_size_get (pkptr));
					fc_mac_trace_print (msg);
					}
				
				if (sv_port_type != FcC_Port_Type_Hub_Port)
					{
					/* Determine the format of the packet					*/
					fc_mac_pk_format (pkptr, pk_format);
				
					if (strcmp (pk_format, "fc_signal") == 0)
						{
						fc_mac_trace_print ("This is a signal packet");
						signal_packet = OPC_TRUE;
						}
					else
						signal_packet = OPC_FALSE;
					
					if (signal_packet)
						{
						/* If this port is of type E, this is an error.		*/
						/* Primitive signals do not flow within the fabric.	*/
						if (sv_port_type == FcC_Port_Type_E)
							fc_mac_error ("Cannot send R_RDY onto fabric");
						
						data_frame = OPC_FALSE;
						
						if (sv_port_type == FcC_Port_Type_Hub_Port)
							my_packet = OPC_FALSE;
						else
							my_packet = OPC_TRUE;
						
						/* This packet belongs to this loop					*/
						pkt_from_outside_loop = OPC_FALSE;
						}
					else 
						{
						if (sv_port_type != FcC_Port_Type_Hub_Port)
							{
							/* Check to see if this packet is originating   */
							/* at this node or somewhere else				*/
							op_pk_nfd_access (pkptr, "Header", &pkt_header_ptr);
							pkt_source_address = pkt_header_ptr->source_addr;
							
							if (fc_supp_port_addresses_match (pkt_source_address, sv_port_address))
								{
								fc_mac_trace_print ("This is my packet");
								my_packet = OPC_TRUE;
								}
							else
								my_packet = OPC_FALSE;
							
							/* Check to see if this a data or a link control frame 	*/
							if (pkt_header_ptr->r_ctl == Fc_PktC_R_CTL_Type_Device_Data)
								{
								data_frame	=	OPC_TRUE;
								fc_mac_trace_print ("This is data packet");
								}
							else
								data_frame	= 	OPC_FALSE;
							
							/* Check to see the Area ID of the packet (from where it		*/
							/* originated) and compare it with the Area ID of the port to 	*/
							/* determine, if this packet belongs to local loop or not.		*/
							if ((pkt_source_address.domain_id == sv_port_address.domain_id) &&
								(pkt_source_address.area_id   == sv_port_address.area_id))
								{
								pkt_from_outside_loop = OPC_FALSE;
								fc_mac_trace_print ("It belongs to this loop");
								}
							else
								pkt_from_outside_loop = OPC_TRUE;
							}
						else
							{
							my_packet = OPC_FALSE;
							data_frame = OPC_TRUE;	/* This does not make any difference for the hub */
							pkt_from_outside_loop = OPC_FALSE; /* This does not make any difference for the hub */
							}
						}
					
					/* Check for the validity of the frame that can be received */
					/* by the mac depending upon the port type, type of packet	*/
					/* and who created it.										*/
					fc_mac_check_packet_from_ul_reception_validity (my_packet, data_frame, pkt_from_outside_loop);
					
					/* We reach this point, indicating that the kind of packet	*/
					/* received is correct. 									*/
					if (!LOOP_PORT && !HUB_PORT)
						{
						/* If we reach here because this is an N/F/E port, 		*/
						/* then we can simply sent the	packet					*/
						fc_mac_encap_and_send_packet (pkptr);
						}
					}
				else
					{
					/* This is the hub port, we just need forward the 	*/
					/* packet without doing	anything to it.				*/
					/* Update the stats									*/
					pkt_size = op_pk_total_size_get (pkptr);
					op_stat_write (bits_sent_shndl, pkt_size);
					op_stat_write (bits_sent_shndl, 0.0);
					
					fc_mac_trace_print ("Schedule sending the packet out to Tx from the Hub");
					fc_mac_schedule_packet_send (pkptr);
					}
				
					
				
						
				
				
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (To_Tx) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "To_Tx", "fc_mac [To_Tx exit execs]")


			/** state (To_Tx) transition processing **/
			FSM_PROFILE_SECTION_IN ("fc_mac [To_Tx trans conditions]", state1_trans_conds)
			FSM_INIT_COND (!LOOP_PORT)
			FSM_TEST_COND (LOOP_PORT)
			FSM_TEST_LOGIC ("To_Tx")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "!LOOP_PORT", "", "To_Tx", "Wait", "tr_3", "fc_mac [To_Tx -> Wait : !LOOP_PORT / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "LOOP_PORT", "", "To_Tx", "Gain_Access", "tr_12", "fc_mac [To_Tx -> Gain_Access : LOOP_PORT / ]")
				}
				/*---------------------------------------------------------*/



			/** state (To_ARM) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "To_ARM", state2_enter_exec, "fc_mac [To_ARM enter execs]")
				FSM_PROFILE_SECTION_IN ("fc_mac [To_ARM enter execs]", state2_enter_exec)
				{
				/** The following scenarios can occur in this state			**/
				/** The packet that has been received can be of one of the 	**/
				/** the following types:									**/
				/** 1. Data frame for this node 							**/
				/** 2. Data frame for another node. This will be the case	**/
				/**    when the node is a switch, hub or the				**/
				/**	   node is a part of an Arbitrated Loop topology.		**/
				/** 3. Link Control Frame for this node 					**/
				/** 4. Link Control Frame for another node. They 			**/
				/**    can also be an ISL (Inter-Switch Link) Frames 		**/	
				/** 5. Token. This will only be for the loops.				**/
				
				/** Different actions will be taken depending upon the pkt	**/
				/** that has been received and the type of the port 		**/
				/** Following lists the combinations and the req. actions	**/
				/** A) Port type == N										**/
				/** 	case 1: 											**/
				/**		case 3: Decapsulate and send the packet				**/	
				/** 	case 2: 											**/
				/** 	case 4: 											**/
				/** 	case 5: This is an error condition					**/
				/**															**/
				/**	B) Port Type == NL										**/
				/** 	case 1: 											**/
				/**		case 3: Decapsulate and send the packet				**/
				/** 	case 2: 											**/
				/** 	case 4: Send out the packet of the same interface	**/
				/** 	case 5: Analyse and either fwd or destroy it		**/
				/**															**/
				/**	C) Port Type == F, E									**/
				/** 	case 1: 											**/
				/** 	case 2: 											**/
				/** 	case 3: 											**/
				/**		case 4: Decapsulate and send the packet				**/
				/** 	case 5: This is an error condition					**/
				/**															**/
				/**	D) Port Type == FL										**/
				/** 	case 1: 											**/
				/**		case 3: Decapsulate and send the packet				**/
				/**		case 2: 											**/
				/** 	case 4: For pkts going outside this loop, 	 		**/
				/**				decapsulate and send the packets. For the 	**/
				/**		        rest, send them out of the same interface	**/
				/** 	case 5: Analyse and either fwd or destroy it		**/
				/**															**/
				/**	E) Port Type == Hub_Port								**/
				/** 	case 1: 											**/
				/** 	case 3: This is an error condition 					**/
				/** 	case 2: 											**/
				/** 	case 4: 											**/
				/**		case 5: Fwd the packet								**/
				
				/* Get the packet											*/
				mac_pkt = op_pk_get (sv_instrm_from_rx);
				pkt_size = op_pk_total_size_get (mac_pkt);
				
				/* Determine the format of the packet						*/
				fc_mac_pk_format (mac_pkt, pk_format);
					
				if (strcmp (pk_format, "fc_signal") == 0)
					{
					fc_mac_trace_print ("Getting a signal frame from the network");
					signal_packet = OPC_TRUE;
					token_packet  = OPC_FALSE;
					}
				else if (strcmp (pk_format, "fc_al_token") == 0)
					{
					fc_mac_trace_print ("Getting a token from the network");
					signal_packet = OPC_FALSE;
					token_packet  = OPC_TRUE;
					}
				else
					{
					signal_packet = OPC_FALSE;
					token_packet  = OPC_FALSE;
					fc_mac_trace_print ("Getting an FC frame from the network");
					
					/* Access the FC frame from the mac pakcet 				*/
					op_pk_nfd_get (mac_pkt, "FC_Frame", &pkptr);
					}
				
				if (trace_active)
					{
					sprintf (msg, "Size: " OPC_PACKET_SIZE_FMT, pkt_size);
					fc_mac_trace_print (msg);
					}
				
				/* Update the stats										*/
				op_stat_write (bits_recv_shndl, pkt_size);
				op_stat_write (bits_recv_shndl, 0.0);
				
				if (signal_packet)
					{
					/* If this port is of type E, this is an error.			*/
					/* Primitive signals do not flow within the fabric.		*/
					if (sv_port_type == FcC_Port_Type_E)
						fc_mac_error ("Cannot recv R_RDY onto fabric");
					
					if (sv_port_type == FcC_Port_Type_Hub_Port)
						my_packet = OPC_FALSE;
					else
						{
						/* Get the port ID to know for which node this 		*/
						/* signal is. For NL/FL ports only					*/
						
						if ((sv_port_type == FcC_Port_Type_NL) || (sv_port_type == FcC_Port_Type_FL))
							{
							op_pk_nfd_access (mac_pkt, "R_RDY", &port_id);
						
							if (port_id == sv_port_address.port_id)
								my_packet = OPC_TRUE;
							else
								my_packet = OPC_FALSE;
							}
						else
							my_packet = OPC_TRUE;
						
						}
					
					data_frame = OPC_FALSE;	
					pkt_from_outside_loop = OPC_FALSE;
					}
				else if (token_packet)
					{
					pkt_from_outside_loop = OPC_FALSE;
					data_frame = OPC_FALSE;	
					my_packet = OPC_FALSE;
					}
				else
					{	
					/* Check to see if this is the destination of the packet 	*/	
					op_pk_nfd_access (pkptr, "Header", &pkt_header_ptr);
					pkt_dest_address = pkt_header_ptr->dest_addr;
					
					if (fc_supp_port_addresses_match (pkt_dest_address, sv_port_address))
						{
						my_packet = OPC_TRUE;
						fc_mac_trace_print ("This packet belongs to me");
						}
					else
						my_packet = OPC_FALSE;
				
					/* Check to see if this a data or a link control frame 		*/
					if (pkt_header_ptr->r_ctl == Fc_PktC_R_CTL_Type_Device_Data)
						{
						data_frame	=	OPC_TRUE;
						fc_mac_trace_print ("This is a data frame");
						}
					else
						data_frame	= 	OPC_FALSE;
					
					/* Check to see the Area ID of the packet (from where it*/
					/* originated) and compare it with the Area ID of the  	*/
					/* port to determine, if this packet belongs to local 	*/
					/* loop or not.											*/
					if ((pkt_dest_address.domain_id == sv_port_address.domain_id) &&
						(pkt_dest_address.area_id   == sv_port_address.area_id))
						{
						fc_mac_trace_print ("This packet belongs to this loop");
						pkt_from_outside_loop = OPC_FALSE;
						}
					else
						pkt_from_outside_loop = OPC_TRUE;
					
					}
				
				if (!signal_packet && !token_packet)
					{
					/* Set the packet back into the mac packet as it might be 	*/
					/* the case, that we don't decap it and send it as it is	*/
					op_pk_nfd_set (mac_pkt, "FC_Frame", pkptr);
					}
				
				/* Check for the validity of the frame that can be received */
				/* by the mac depending upon the port type, type of packet	*/
				/* and who created it.										*/
				fc_mac_check_packet_from_link_reception_validity (my_packet, token_packet);
				
				/* We reach this point, indicating that the kind of packet	*/
				/* received is correct. If this is a hub port, then in that	*/
				/* case, we just need to forward the packet without doing	*/
				/* anything to it.											*/
				if (sv_port_type == FcC_Port_Type_Hub_Port)
					{
					fc_mac_trace_print ("Sending the packet to the hub module");
					op_pk_send (mac_pkt, sv_outstrm_to_arm);	
					}
				else if (token_packet)
					{
					/* Get the source of the token							*/
					op_pk_nfd_access (mac_pkt, "Source", &source);
					
					/* Check to see if this is an access token or not		*/
					op_pk_nfd_access (mac_pkt, "Access_Bit", &temp_int);
					
					/* Check to see if this my own packet or not			*/
					op_pk_nfd_access (mac_pkt, "ALPA", &alpa);
						
					if (temp_int == 1)
						{
						/* This is an access token							*/
						access_bit = OPC_TRUE;
						
						fc_mac_trace_print ("Access token received. Reseting the access bit.");
						
						if (source == sv_port_address.port_id)
							{
							/* Destroy the token							*/
							op_pk_destroy (mac_pkt);
							
							fc_mac_trace_print ("This is my token. Destroying it.");
							}
						else
							{
							/* Forward the packet on the same interface		*/
							fc_mac_schedule_packet_send (mac_pkt);
							
							fc_mac_trace_print ("This is not my token. Forwarding it.");
							
							if (data_to_send)
								/* Send a token to gain access				*/
								fc_mac_send_token_to_gain_access ();
							}
						}
					else
						{
						/* This is not an access token						*/
						
						/* This is my token and ALPA is same as my ID		*/
						if (((alpa == -1) && (source == sv_port_address.port_id)) || (alpa == sv_port_address.port_id))
							{
							fc_mac_trace_print ("This is my token.");
							
							if (!access_to_loop && data_to_send)
								{
								/* Gain the access to the loop				*/
								access_to_loop = OPC_TRUE;
								
								fc_mac_trace_print ("Access to the loop gained");
								
								/* Set the access bit to FALSE for end-devices	*/
								if (sv_port_type != FcC_Port_Type_FL)
									access_bit = OPC_FALSE;
								else
									/* Access bit should be set to TRUE so that	*/
									/* devices can arbitrate					*/
									access_bit = OPC_TRUE;
								
								if (trace_active)
									{
									int i;
									for (i = 0; i < oms_buffer_bgutil_num_packets_get (loop_buffer, OPC_NIL); i++)
										{
										pkptr = oms_buffer_bgutil_access (loop_buffer, i, OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL);
										op_pk_print (pkptr);
										}
									}
								/* Move the packets from the loop_buffer to the */
								/* mac_buffer and send them						*/
								while (!oms_buffer_bgutil_is_empty (loop_buffer))
									{
									pkptr = oms_buffer_bgutil_dequeue (loop_buffer);
									fc_mac_encap_and_send_packet (pkptr);
									}
								}
							
							fc_mac_trace_print ("Destroying the token");
							
							/* Destroy the token							*/
							op_pk_destroy (mac_pkt);
							}
						else
							{
							/* This is not my token							*/
							if (access_to_loop)
								{
								fc_mac_trace_print ("Already have access to the loop. Destroying any other token.");
								op_pk_destroy (mac_pkt);
								}
							else
								{
								if (access_bit && data_to_send && (alpa > sv_port_address.port_id))
									{
									fc_mac_trace_print ("Changed the value of token");
									op_pk_nfd_set (mac_pkt, "ALPA", sv_port_address.port_id);
									}
								
								fc_mac_trace_print ("Forwarding the token");
								
								/* Forward the packet on the same interface	*/
								fc_mac_schedule_packet_send (mac_pkt);
								
								}	/* Does not have access to the loop		*/
							}	/* This is not my token						*/
						}	/* This is not an access token					*/	
					} 	/* End of token packet								*/
				else
					{
					/* If this is a loop port, we just need to send the  	*/
					/* packet on the same interface							*/
					if (!my_packet && ((sv_port_type == FcC_Port_Type_NL) ||
						((sv_port_type == FcC_Port_Type_FL) && !pkt_from_outside_loop)))
						{
						fc_mac_trace_print ("Loop port: Sending out the packet back on the loop");
						
						if (!signal_packet)
							{
							/* Get the value from the IDLE field			*/
							op_pk_nfd_access (mac_pkt, "IDLE", &alpa);
							
							if (access_bit && data_to_send && ((alpa > sv_port_address.port_id) || (alpa == -1)))
								op_pk_nfd_set (mac_pkt, "IDLE", sv_port_address.port_id);
							}
						
						/* Send the packet out on the same interface 		*/
						fc_mac_schedule_packet_send (mac_pkt);
						}
					else
						{
						/* This is either port type N, F or E OR it is of 	*/
						/* type FL but the packet is from outside loop or 	*/
						/* it is its own packet. In either case,decapsulate	*/
						/* the packet and send it to ARM for frames and		*/
						/* just send it for the the signal packets			*/
						
						/* Reset the size to take into account the decoding	*/
						/* scheme											*/
						pkt_size = op_pk_total_size_get (mac_pkt);
						
						op_pk_total_size_set (mac_pkt, (pkt_size * FC_MAC_DECODING_FACTOR));
						
						if (!signal_packet)
							op_pk_nfd_get (mac_pkt, "FC_Frame", &fc_frame);
						else
							fc_frame = mac_pkt;
						
						if ((sv_port_type == FcC_Port_Type_FL) || (sv_port_type == FcC_Port_Type_NL))
							{
							if (!signal_packet && !fc_mac_is_packet_ack (fc_frame))
								{
								/* Get the value from the IDLE field			*/
								op_pk_nfd_access (mac_pkt, "IDLE", &alpa);
								
								/* Get the source address from the packet		*/
								op_pk_nfd_access (fc_frame, "Header", &pkt_header_ptr);
								pkt_source_address = pkt_header_ptr->source_addr;
								
								/* Create a token								*/
								token_ptr = op_pk_create_fmt ("fc_al_token");
								op_pk_nfd_set (token_ptr, "Access_Bit", 0);
								
								/* Set the Source to be the ALPA of the node	*/
								/* In case that this data frame is coming from 	*/
								/* outside the loop, we need to set the source	*/
								/* to be that of the switch, ie. 0				*/
								if ((pkt_source_address.domain_id == sv_port_address.domain_id) &&
									(pkt_source_address.area_id == sv_port_address.area_id))
									op_pk_nfd_set (token_ptr, "Source", pkt_source_address.port_id);
								else
									op_pk_nfd_set (token_ptr, "Source", 0);
								op_pk_nfd_set (token_ptr, "ALPA", alpa);
								
								if (access_bit && data_to_send && ((alpa > sv_port_address.port_id) || (alpa == -1)))
									op_pk_nfd_set (token_ptr, "ALPA", sv_port_address.port_id);
								
								fc_mac_trace_print ("Generated a token. Sending it onto the network");
								fc_mac_encap_and_send_packet (token_ptr);
								}
							}
						
						if (trace_active)
							{
							sprintf (msg, "Sending the packet to the ARM module of size %.2f", (double) op_pk_total_size_get (fc_frame));
							fc_mac_trace_print (msg);
							}
						
						/* Time stamp the packet if the packet is entering the fabric. We will compare the time the	*/
						/* packet has sent within the fabric and discard it, if it has spent more than the 			*/
						/* stipulated time, FCC_R_A_TOV																*/
						if (!signal_packet && ((sv_port_type == FcC_Port_Type_FL) || (sv_port_type == FcC_Port_Type_F)))
							op_pk_nfd_set (fc_frame, "FAB_TS", op_sim_time ());
						
						/* Also time stamp the packet when it is entering the switch. We will discard the packet 	*/
						/* when it is leaving this switch, if it has spent more time here than the stipulated		*/
						/* time, FCC_E_D_TOV																		*/
						if ((sv_port_type == FcC_Port_Type_F) || (sv_port_type == FcC_Port_Type_FL) || (sv_port_type == FcC_Port_Type_E))
							op_pk_stamp (fc_frame);
						
						/* Send the packet to the upper layer				*/	
						op_pk_send (fc_frame, sv_outstrm_to_arm);
						
						if (!signal_packet)
							/* Destroy the mac packet						*/
							op_pk_destroy (mac_pkt);
						}
					}
					
					
					
						
				
					
				
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (To_ARM) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "To_ARM", "fc_mac [To_ARM exit execs]")


			/** state (To_ARM) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "To_ARM", "Wait", "tr_10", "fc_mac [To_ARM -> Wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "Wait", state3_enter_exec, "fc_mac [Wait enter execs]")
				FSM_PROFILE_SECTION_IN ("fc_mac [Wait enter execs]", state3_enter_exec)
				{
				/* Check to see if the trace is active or not */
				if ((LTRACE_FC_MAC_ACTIVE && (sv_port_type != FcC_Port_Type_Hub_Port)) ||
					(LTRACE_FC_HUB_ACTIVE && (sv_port_type == FcC_Port_Type_Hub_Port)))
					trace_active = OPC_TRUE;
				else
					trace_active = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"fc_mac")


			/** state (Wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Wait", "fc_mac [Wait exit execs]")
				FSM_PROFILE_SECTION_IN ("fc_mac [Wait exit execs]", state3_exit_exec)
				{
				/* Capture the type of interrupt into this place-holder. It is used in the	*/
				/* Header Block (HB) to define the transition out of here.					*/
				intrpt_type = op_intrpt_type ();
				
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* Determine the stream index onto which it is coming	*/
					intrpt_strm = op_intrpt_strm ();
					}
				else if (intrpt_type == OPC_INTRPT_SELF)
					{
					/* Get the intrpt code								   	*/
					intrpt_code = op_intrpt_code ();
					
					if (intrpt_code == FcC_Pr_Intrpt_Type_Tx_Free_To_Send)
						{
						/* Check to see if there are any more packets or not	*/
						if (oms_buffer_bgutil_num_packets_get (mac_buffer, OPC_NIL) <= 0.0)
							{
							tx_free_to_send = OPC_TRUE;
							
							if (LOOP_PORT)
								{
								/* Check to see if we can give up the access to the */
								/* loop or not. We will give up the access if there	*/
								/* are no more packets waiting						*/
								if (!last_pkt_conn_class1 && oms_buffer_bgutil_is_empty (loop_buffer) && access_to_loop)
									{
									data_to_send = OPC_FALSE;
									access_to_loop = OPC_FALSE;
									pending_request = OPC_FALSE;
									
									/* Send a token so that access bit can be reset	*/
									token_ptr = op_pk_create_fmt ("fc_al_token");
									op_pk_nfd_set (token_ptr, "Access_Bit", 1);
									op_pk_nfd_set (token_ptr, "Source", sv_port_address.port_id);
									op_pk_nfd_set (token_ptr, "ALPA", sv_port_address.port_id);
									
									fc_mac_trace_print ("Sending token to reset access bit");
									fc_mac_encap_and_send_packet (token_ptr);
									}
								}
							}
						else
							{
							/* Access the packet from the top of the buffer to get	*/
							/* the bgutil delay value. 								*/
							bgutil_delay = 0.0;
							pkptr = oms_buffer_bgutil_access (mac_buffer, 0, OPC_NIL, OPC_NIL, OPC_NIL, &bgutil_delay);
							
							/* Remove the packet from the buffer and send it.		*/
							pkptr = oms_buffer_bgutil_dequeue (mac_buffer);
							
							if (pkptr != OPC_NIL)
								fc_mac_send_packet (pkptr, bgutil_delay);
							else
								{
								oms_buffer_bgutil_pool_report (mac_buffer_pool, "Debug");
								fc_mac_error ("Packet pointer is NIL from the buffer");
								}
							}
						}
					else
						fc_mac_error ("Self Intrpt of unidentified type received");		
					}
				else
					fc_mac_error ("Unidentified intrpt type received");		
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (Wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("fc_mac [Wait trans conditions]", state3_trans_conds)
			FSM_INIT_COND (PKT_FROM_ARM)
			FSM_TEST_COND (PKT_FROM_RX)
			FSM_TEST_COND (PACKET_SEND)
			FSM_TEST_LOGIC ("Wait")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "PKT_FROM_ARM", "", "Wait", "To_Tx", "tr_5", "fc_mac [Wait -> To_Tx : PKT_FROM_ARM / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "PKT_FROM_RX", "", "Wait", "To_ARM", "tr_7", "fc_mac [Wait -> To_ARM : PKT_FROM_RX / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "PACKET_SEND", "", "Wait", "Wait", "tr_35", "fc_mac [Wait -> Wait : PACKET_SEND / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Gain_Access) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "Gain_Access", state4_enter_exec, "fc_mac [Gain_Access enter execs]")
				FSM_PROFILE_SECTION_IN ("fc_mac [Gain_Access enter execs]", state4_enter_exec)
				{
				/** We need to determine, if we need to gain access to the loop or not	**/
				/** The following conditions can occur									**/
				/**	   For data packets, gain access to the loop						**/
				/**    For link control packets, simply send them						**/
				
				/* Check the SOF of the packet. This will be done only for fc_frames	*/
				if (signal_packet)
					sof = OPC_INT_INVALID;
				else
					op_pk_nfd_access (pkptr, "SOF", &sof);
				
				/* Set the data to send to TRUE if need be								*/
				if (data_frame || (sof == FcC_SOF_Connect_Class1))
					data_to_send = OPC_TRUE;
				else
					{
					/* These are signal /control packets sent by the ARM				*/
					fc_mac_trace_print ("Node does not need access to the loop to send the control frames");
					
					/* Send the packet													*/
					fc_mac_encap_and_send_packet (pkptr);
					pkptr = OPC_NIL;
					}
				
				/* If we have data to send and the current packet is a data packet		*/
				/* or it is a connect msg, then try to see if we have access to the 	*/
				/* loop or not in order to send it. We do not need the access to send 	*/
				/* the signal packets													*/
				if (data_to_send && (data_frame || (sof == FcC_SOF_Connect_Class1)))
					{
					/* Check to see if we have access to the loop or not				*/
					if (access_to_loop)
						{
						fc_mac_trace_print ("Node has access to the loop");
						fc_mac_encap_and_send_packet (pkptr);
						}
					else
						{
						fc_mac_trace_print ("Node does not has access to the loop");
						fc_mac_trace_print ("Inserting the data packet into buffer");
					   	
						fc_mac_enqueue_packet (loop_buffer, pkptr);
						pkptr = OPC_NIL;
						
						if (!pending_request)
							{
							fc_mac_send_token_to_gain_access ();
					 		pending_request = OPC_TRUE;
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (Gain_Access) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "Gain_Access", "fc_mac [Gain_Access exit execs]")


			/** state (Gain_Access) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "Gain_Access", "Wait", "tr_38", "fc_mac [Gain_Access -> Wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"fc_mac")
		}
	}




void
_op_fc_mac_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_fc_mac_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_fc_mac_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_fc_mac_svar function. */
#undef sv_mac_objid
#undef sv_instrm_from_arm
#undef sv_instrm_from_rx
#undef sv_outstrm_to_arm
#undef sv_outstrm_to_tx
#undef sv_port_address
#undef sv_node_objid
#undef sv_port_type
#undef access_to_loop
#undef bits_recv_shndl
#undef bits_sent_shndl
#undef bits_fwd_shndl
#undef self_intrpt_hndl
#undef pending_request
#undef data_rate
#undef mac_buffer_pool
#undef mac_buffer
#undef loop_buffer
#undef tx_free_to_send
#undef data_to_send
#undef access_bit
#undef last_pkt_conn_class1
#undef trace_active
#undef log_hndl
#undef stat_array

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_fc_mac_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_fc_mac_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (fc_mac)",
		sizeof (fc_mac_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_fc_mac_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	fc_mac_state * ptr;
	FIN_MT (_op_fc_mac_alloc (obtype))

	ptr = (fc_mac_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "fc_mac [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_fc_mac_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	fc_mac_state		*prs_ptr;

	FIN_MT (_op_fc_mac_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (fc_mac_state *)gen_ptr;

	if (strcmp ("sv_mac_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_mac_objid);
		FOUT
		}
	if (strcmp ("sv_instrm_from_arm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_instrm_from_arm);
		FOUT
		}
	if (strcmp ("sv_instrm_from_rx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_instrm_from_rx);
		FOUT
		}
	if (strcmp ("sv_outstrm_to_arm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_outstrm_to_arm);
		FOUT
		}
	if (strcmp ("sv_outstrm_to_tx" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_outstrm_to_tx);
		FOUT
		}
	if (strcmp ("sv_port_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_port_address);
		FOUT
		}
	if (strcmp ("sv_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_node_objid);
		FOUT
		}
	if (strcmp ("sv_port_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sv_port_type);
		FOUT
		}
	if (strcmp ("access_to_loop" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->access_to_loop);
		FOUT
		}
	if (strcmp ("bits_recv_shndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bits_recv_shndl);
		FOUT
		}
	if (strcmp ("bits_sent_shndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bits_sent_shndl);
		FOUT
		}
	if (strcmp ("bits_fwd_shndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bits_fwd_shndl);
		FOUT
		}
	if (strcmp ("self_intrpt_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->self_intrpt_hndl);
		FOUT
		}
	if (strcmp ("pending_request" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pending_request);
		FOUT
		}
	if (strcmp ("data_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->data_rate);
		FOUT
		}
	if (strcmp ("mac_buffer_pool" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_buffer_pool);
		FOUT
		}
	if (strcmp ("mac_buffer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_buffer);
		FOUT
		}
	if (strcmp ("loop_buffer" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->loop_buffer);
		FOUT
		}
	if (strcmp ("tx_free_to_send" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tx_free_to_send);
		FOUT
		}
	if (strcmp ("data_to_send" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->data_to_send);
		FOUT
		}
	if (strcmp ("access_bit" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->access_bit);
		FOUT
		}
	if (strcmp ("last_pkt_conn_class1" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->last_pkt_conn_class1);
		FOUT
		}
	if (strcmp ("trace_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->trace_active);
		FOUT
		}
	if (strcmp ("log_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->log_hndl);
		FOUT
		}
	if (strcmp ("stat_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stat_array);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

