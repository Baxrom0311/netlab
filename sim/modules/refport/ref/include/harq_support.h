/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/harq_support.h (23553 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of wimax_attribute_definer, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/****************************************/
/*      Copyright (c) 2006-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* This package defines the external interfaces for users to use the HARQ (Hybrid ARQ) packet combining scheme for wireless transmissions.					*/
/* Simply put, HARQ is a stop-and-wait protocol. A packet is transmitted on "HARQ channel". The receiver is responsible for acknowledging					*/
/* successful or unsuccessful receipt of this packet. If packet is unsuccessful, it is retransmitted. Retransmission schemes can differ.					*/
/* In a basic scheme such as Chase Combining, exact copy is retransmitted. Another scheme (incremental redundancy) retransmits the packet					*/
/* in pieces.																																				*/
/* This package is written to preserve generality of the module as much as possible. The following features are included:									*/
/* 1) Giving an HARQ channel to the caller depending upon the buffer size and buffer aggregation.															*/
/* 2) Accepting an incoming packet and encoding it with HARQ information. If the caller further encapsulates/segments this MAC packet, then					*/
/* the caller must preserve the "harq information" field by making its copies, and also indicate how much fraction this segment is with respect to			*/
/* the original packet. HARQ module uses this information correctly to compute chase combining coding gains. HARQ module by default assumes all segments	*/
/* must be received for the original MAC to be reconstructed. However this default scheme can be customized further.										*/
/* 3) Calculating the coding gain of the received packets. This is done by default using an additive SNR scheme.											*/
/* 4) Supporting implicit and explicit acknowledgements: In implicit acknowledgements, the caller must simply schedule a new transmission on the HARQ		*/
/* channel in usage. The caller also has the option to forcibly remove the channel from "ack-waiting" state. In this case, the package assumes the 			*/
/* caller has taken care of the ack somehow. In WiMAX for example, this can be done by scheduling 0 duration bursts.										*/
/* For explicit acknowledgements, the package stores HARQ channels to be acked in a data structure with a "running ack delay timer" as specified by the 	*/
/* caller. The package assumes that the caller calls a function periodically based upon its own notion of unit time (which is 1 delay unit for HARQ).		*/
/* In WiMAX, this is frame duration. After the package makes n calls (n = ack delay), all channels scheduled for acknowledgement are returned to the caller.*/
/* The caller then assumes the responsibility of transmitting acks.																							*/
/* 5) ack processing and retransmittion: Both implicit and explicit acknowledgements are processed appropriately. Consideration is given to maximum 		*/
/* possible retransmission attempts. Retransmission packets are returned to the caller is retransmission must be done on a channel.							*/
/* 6) Other features: Flushing HARQ state (for mobility etc.) is supported. Also various traces/statistics help the caller give more transparency.			*/
/* Most of the data structures are purposefully kept opaque. All such opaque data structures are defined in harq_support.ex.c. 								*/	
/* 7) This package also defines interfaces that allows the user to model lost transmission packets and/or grants. In some cases, such losses are			*/
/* unavoidable, and the package provides functionality to handle these losses in a graceful manner.															*/									

#ifndef HDR_HARQ_SUPPORT_H
#define HDR_HARQ_SUPPORT_H

#include "oms_dim_stat_support.h"

EXTERN_C_BEGIN

#define			HARQC_REQUEST_TRANSMISSION_CHANNEL 	-1 
#define			HARQC_INVALID_CHANNEL				-2	
#define			HARQC_MAX_CHANNELS					16
#define			HARQC_INVALID_USER					-10
	
/* The scheme with which packets are combined for higher coding gains.																						*/
typedef enum HarqT_Combining_Scheme
	{
	HarqC_Chase_Combining
	/*add future schemes here.																																*/
	} HarqT_Combining_Scheme;

/* Role of the entity using this connection																													*/
typedef enum HarqT_Entity_Role
	{
	HarqC_Transmitter,
	HarqC_Receiver
	} HarqT_Entity_Role;

/* The acknowledgement method to HARQ packet. If chosen as implicit, receiver does not send an acknowledgement.												*/
/* Instead it is assumed that the sender does the implicit acknowledgement in some way (most typical: Send a new HARQ packet over the same channel)			*/
/* If chosen to explicit, the ack_delay value in the HARQ connection is used to "schedule" an acknowledgement.												*/
/* In this case, the caller notifies this package that its "basic unit" time has now passed and requests a list												*/
/* of various HARQ connections which must be acknowledged at the present time. For WiMAX, this basic unit time = frame creation time 						*/
typedef enum HarqT_Ack_Method
	{
	HarqC_Ack_Implicit,
	HarqC_Ack_Explicit
	} HarqT_Ack_Method;

/* "HARQ connection" parameters: An HARQ connection is an abstraction of a pipe between a transmitter and a receiver.										*/
/* Caller can define the connection any way. Typically the connection is tied to an entity (basic_cid for WiMAX)											*/
/* Caller is provided with useful statistic handles. Caller may or may not use them. If the caller uses them, appropriate statistics are written.			*/	
typedef struct HarqT_Conn_Parameters
	{
	int							max_rxmt;
	int							ack_delay;
	int							buffer_size;
	Boolean						buffer_aggr_flag;
	int							num_channels;
	HarqT_Ack_Method			ack_method; 						/* Caller must indicate method of acknowledgement.										*/
	HarqT_Entity_Role			harq_role; 							/* Caller must share whether it is a transmitter or a receiver for this HARQ connection.*/
	void*						harq_custom_conn_params_ptr; 		/* Generic pointer for client specific data structures. 								*/
	
	/* Various stathandle definitions. The caller can declare them from the process context. If a stathandle is available, HARQ will write the statistic.	*/
	Stathandle					avail_chan_stathandle;											
	Stathandle					load_stathandle;
	Stathandle					throughput_stathandle;
	Stathandle					delay_stathandle; 
	Stathandle					tx_rate_stathandle;
	Stathandle					rxt_rate_stathandle;												
	Stathandle					dropped_rate_stathandle;			
	} HarqT_Conn_Parameters;

/* HARQ specific information of a packet going on an HARQ channel.																							*/
typedef struct HarqT_Packet_Info
	{
	OpT_Int64					connection_identifier; 				/* The connection ID used by this packet.												*/
	int*						harq_channel_id_ptr; 				/* This is a live pointer with only once allocated memory. When the channel is released	*/
																	/* it is given back to appropriate (free/ack waiting) list.								*/
	Boolean						is_new_transmission;				/* Indicates whether the packet is a new packet or retransmission.						*/	
	Boolean						is_decode_success; 					/* This field is added because HARQ packet is "never" dropped in pipelines. 			*/
																	/* However the MAC must know what pipeline actually decided based upon cumulative SNR. 	*/
	OpT_Packet_Size				packet_size; 						/* This field helps the receiver to know what was the incoming packet size.				*/
	} HarqT_Packet_Info;

/* All relevant information of the connection is kept in a structure, and the pointer to this structure is returned to the client.							*/
typedef	struct HarqT_Conn_Info		HarqT_Conn_Info;	
typedef	HarqT_Conn_Info*			HarqT_Handle;

/* The following function defines a callback for the benefit of the client. This callback gives the client the packet stored on 							*/
/* the retransmission channel. The client can process this packet for its own benefit and extract any custom information									*/
/* necessary to originate an appropriate retransmission on the given HARQ handle and HARQ channel.															*/
/* For example, WiMAX requires service flow element to originate a retransmission request, which can be found from the "cid" field of the packet.			*/
typedef void*
	(*HarqT_Custom_Information_Retrieval_Proc) (Packet* harq_retransmission_pkptr);

/* Available traces																																			*/
/* To be used by the caller																																	*/
#define			HARQ_TRACE_ALL_UL_CHANNELS		op_prg_odb_ltrace_active("harq_all_uplink_channels")
#define			HARQ_TRACE_ALL_DL_CHANNELS		op_prg_odb_ltrace_active("harq_all_downlink_channels")
#define			HARQ_EXPLICIT_ACK_TRACE			op_prg_odb_ltrace_active("harq_explicit_ack_channels")

/* To trace a particular channel for a given HARQ connection, use the trace: "ltrace <conn_id>/<channel_id>.												*/
/* For example, for HARQ connection 100 and channel 1, you can use the string: "ltrace 100/1". This trace prints out the whole lifecycle of the channel.	*/
/* Also in order to use this trace, the users must manually uncomment the line #define HARQD_CHANNEL_TRACE and recompile the code. This is so, because it 	*/
/* is extremely expensive operation of checking whether the string in the trace is active everytime we run debugger. However note that you will only have	*/
/* to recompile the file harq_support.ex.c, because that's the only file where all HARQ API is condensed and which is using this trace.						*/
#define HARQD_CHANNEL_TRACE
#ifndef OPD_NO_DEBUG
#ifdef HARQD_CHANNEL_TRACE
Boolean		harq_support_channel_trace_active(OpT_Int64 connection_identifier, int harq_channel_id);
#else
#define 	harq_support_channel_trace_active(conn_info_ptr, harq_channel_id)	(OPC_FALSE)
#endif
#endif

/**************************************************************Externally Callable Functions*****************************************************************/

/* Client must pass a "globally unique" 64bit integer in the registration function.	If clients are supporting mobility etc., it is							*/
/* mandatory that the key is unique for each transmitter-receiver pair. 																					*/	
/* NOTE!!!! The package will not check for you for conflicts. So you are responsible for conflict avoidance.												*/
/* This function returns a connection handle that the caller must use for HARQ transmission/reception etc.													*/
/* IMPORTANT!!!! This function MUST be called from both ends of the HARQ connection (transmitter and receiver) to get separate handles.						*/
HarqT_Handle 
	harq_support_conn_params_register (HarqT_Conn_Parameters* harq_conn_params_ptr, HarqT_Entity_Role harq_role, OpT_Int64 connection_identifier);

/* Reverse function that returns HARQ connection parameters given a valid HARQ handle.																		*/	
HarqT_Conn_Parameters* 
	harq_support_conn_params_get (HarqT_Handle  harq_handle);

/* This function finds an "HARQ channel" to send an HARQ packet for a particular "HARQ connection".															*/
/* HARQ can transmit packets in parallel over "multiple channels". Each channel is a hypothetical stop-and-wait protocol machine.							*/
/* If the caller wants to find the next available new HARQ channel, pass the value HARQC_REQUEST_TRANSMITTER_CHANNEL in 3rd argument.						*/	
/* If the function is successful in finding the channel, it will have the channel number filled in harq_channel.											*/
/* Apart from returning the channel, this function also fills size_fitted, which tells the caller how much packet can be fitted								*/
/* in this channel. Not all the packet_size can be fitted due to HARQ buffer limitations.																	*/
/* The caller can pass an existing channel, in which case, this function only determines if the incoming packet_size can be fitted.							*/
/* If the incoming packet_size cannot be fitted fully, the caller must call this function again with the channel value = HARQC_REQUEST_TRANSMISSION_CHANNEL	*/
/* with an appropriate packet size.																															*/
/* The return value of this function indicates whether the channel being returned comes from ack_waiting list. This only concerns implicit ack channels.	*/
/* The caller is at its own discretion to make use of this return value. In WiMAX, this is used to create implicit ack IEs for example.						*/
/* Note that this return value will only be relevant for request of a new channel. If the caller is trying to reuse the same channel, OPC_FALSE is returned	*/
/* by default.																																				*/
Boolean 
	harq_support_transmission_channel_find (HarqT_Handle conn_handle, OpT_Packet_Size packet_size, int* harq_channel_ptr, OpT_Packet_Size* size_fitted_ptr);

/* The following function marks the beginning or inception of a transmission over the given connection. Such a marking ensures that in cases where			*/
/* packets are lost in air without indication to this package (by executing harq_support_packet_receive_update), corrective actions are taken gracefully.	*/
void
	harq_support_transmission_inception_indicate (HarqT_Handle conn_handle, int harq_channel);

/* A function that takes the packet to transmit on an HARQ channel. 																						*/
/* IMPORTANT: If there is a "phy layer" packet beneath the MAC packet, then such a packet must be passed on this function.									*/
/* If further encoding/segmentation must be done, then the caller should make a copy of field "harq information". If the packet is a segment				*/
/* of the whole packet, caller should posses the knowledge of the fraction this segment represents with respect to the whole packet.						*/
/* User must use the same function for retransmission by passing pkptr == OPC_NIL. The retransmitted HARQ packet is available at the return value.			*/
/* After HARQ adds its own information to this packet, caller can transmit it to the phy																	*/
Packet*
	harq_support_packet_transmission_prepare (HarqT_Handle conn_handle, Packet* pkpptr, int harq_channel, void *harq_tx_state_custom_info_ptr);

/* This function aborts a transmission if there is no packet to transmit. This happens in WiMAX for example, if a grant										*/
/* is allocated but there is no packet to transmit. Notice that transmissions can only be aborted for new transmissions.									*/
void 
	harq_support_transmission_abort (HarqT_Conn_Info* conn_handle, int harq_channel);

/* Copy and destroy procs for the field "harq information" on the packet. 																					*/
/* these are made public because caller may need to further encapsulate/segment the MAC packet after harq preparation.										*/
HarqT_Packet_Info* 			
	harq_support_pk_info_mem_copy (HarqT_Packet_Info* copy_structure);

void				 		
	harq_support_pk_info_mem_destroy (HarqT_Packet_Info* destroy_structure);

/* This function computes coding gain of the current transmission over its previous copies (if any)															*/
/* For Chase Combining, SNR value of the packet is added to its previous copy for a higher coding gain.														*/
/* The last argument provides the fraction of packet of the overall MAC/PHY if packet is further segmented after HARQ encoding.								*/
/* We assume that the caller has preserved the HARQ encoding on each segment in that case.																	*/
void 
	harq_support_packet_coding_gain_calculate (HarqT_Packet_Info* harq_pk_info_ptr, HarqT_Combining_Scheme harq_scheme, double* current_snr_db, 
		double packet_fraction);

/* This function marks the packet if it fails decoding. This is done so that MAC can drop the packets appropriately since the pipelines do not drop it.		*/
/* Typically the below 2 functions are called from the last stage of pipelines. HARQ packets must never be dropped at the pipelines. 						*/
void
	harq_support_packet_decode_failed (HarqT_Packet_Info* harq_pk_info_ptr);

/* This function marks the packet if it succeeded decoding. 																								*/
void
	harq_support_packet_decode_succeeded (HarqT_Packet_Info* harq_pk_info_ptr);

/* The packet must be received either at phy or MAC. This function can be called from anywhere.																*/
/* The important point is that harq_pk_info_ptr must be up-to-date, i.e. the decision of packet acceptance/rejection must be made at this point.			*/
/* If the return value of this function is OPC_FALSE, then it means sender has already tried max_retries.													*/
/* This information can convey to the caller if it needs to take into account the fact that sender can no longer resend										*/
/* the packet and does not deserve extra resources for the same.																							*/
/* For the benefit of the receiver, this function fills in 2 things: a) whether the packet was decoded, b) which harq channel it came in.					*/
/* Notice that each individual segment can update the same receiver stage, which also stores the knowledge of whether packet is decoded.					*/
/* All such segments are captured at the PHY/MAC. The caller can maintain its own bookkeeping of all segments belonging to the same MAC packet,				*/
/* and once the whole packet is reconstructed, can decide whether it needs to update the receiver state or not. This function is called exactly once		*/
/* for each MAC PDU reception (whether successful/failed) because behind the scenes, it does acknowledgement management.									*/
Boolean
	harq_support_packet_receive_update (HarqT_Packet_Info* harq_pk_info_ptr, Boolean* is_packet_decoded, int* harq_channel_ptr, 
		Boolean update_receiver_state);

/* This function updates the receiver state at the reception of each packet segment belonging to the whole MAC PDU.											*/
void
	harq_support_packet_segment_receive_update (HarqT_Packet_Info* harq_pk_info_ptr);

/* The following function takes the connection handle and HARQ channel ID and returns if this connection is acknowledged.									*/
/* OPC_TRUE = ACK and OPC_FALSE = NACK. At this time, we assume acknowledgements do not get lost or corrupted.												*/	
Boolean
	harq_support_connection_acknowledge (HarqT_Handle conn_handle, int harq_channel_id);

/* This function takes a connection handle and an HARQ channel ID and finds if the last transmission was new/retransmission.								*/
Boolean
	harq_support_last_transmission_was_new (HarqT_Handle conn_handle, int harq_channel_id);

/* The following function returns all the channels whose transmissions were "lost in air". 																	*/
/* It is expected that the caller would provide an array to the function with appropriate size. Boundary of the array is indicated by 						*/
/* HARQC_INVALID_CHANNLEL. 																																	*/
void
	harq_support_lost_transmission_channels_return (HarqT_Handle conn_handle, int* lost_transmission_channels);

/* The following function forces a NACK on a particular channel of a given connection. This is typically done when a packet is lost in air without			*/
/* executing the function harq_support_packet_receive_update.																								*/
void
	harq_support_nack_force (HarqT_Conn_Info* conn_info_ptr, int harq_channel);

/* This function returns the HARQ channels whose explicit ack_delay timer has become 0 for the given handle.												*/
/* The caller can utilize this information to elicit acknowledgements for the HARQ channels in question.													*/
/* The return value is passed in an array, whose elements are filled by channel_ids. The size of array = num_channels										*/
/* for the given handle (which the caller knows). The number of elements is indicated by the boundary with													*/
/* channel_id set to HARQC_INVALID_CHANNEL.																													*/
/* NOTE: It is the caller's responsibility to do memory management with the array in question.																*/
void
	harq_support_explicit_ack_connections_return (HarqT_Handle conn_handle, int* explicit_ack_channels);

/* The function that must be called to process the received acknowledgements.																				*/
/* In this function, the caller passes the connection handle, channel for which an ack																		*/
/* has been received, and whether the packet is acked or nacked.																							*/
/* If the return value is OPC_COMPCODE_FAILURE, it means that the harq_channel is cleared																	*/
/* for transmission. This can happen for an ack or max retry exceed. Otherwise, this channel																*/
/* is still blocked, and the caller may take appropriate action.																							*/
Compcode 
	harq_support_ack_nack_process (HarqT_Handle conn_handle, int harq_channel, Boolean is_packet_acked);

/* This function returns the size of the packet that needs to be retransmitted to the caller.																*/
/* This is important in connection oriented systems (WiMAX), where a prior allocation must be made.															*/
OpT_Packet_Size
	harq_support_retransmission_size_request (HarqT_Handle conn_handle, int harq_channel);

/* Given the HARQ handle, channel and a custom callback procedure, the following function returns client specific information								*/
/* that may be needed to retransmit the HARQ packet on the given handle and channel.																		*/
void*
	harq_support_custom_retransmission_information_retrieve (HarqT_Handle conn_handle, int harq_channel, 
		HarqT_Custom_Information_Retrieval_Proc custom_proc);

/* Function to return the size of the implicit ack-waiting list. 																							*/
int
	harq_support_implicit_ack_channel_num_get (HarqT_Conn_Info*	conn_info_ptr);
	
/* This function is called to "remove" an ack waiting channel if it is for an implicit acknowledgement.														*/
/* caller may use this function to get implicit acks out as fast as possible. The return value is the channel ID.											*/
/* Only one channel at a time can be removed. The channel becomes free once it is removed from ack waiting state.											*/
/* If the return value is HARQC_INVALID_CHANNEL, then that's the indication that no channel is currently waiting for ack.									*/
int
	harq_support_one_implicit_ack_channel_remove (HarqT_Conn_Info* conn_info_ptr);

/* This function flushes the HARQ connection. This is done when the transmitter-receiver no longer communicate due to										*/
/* mobility or node failures etc.																															*/	
void 
	harq_support_connection_flush (HarqT_Handle conn_handle);

/* Function to print the information/parameters of HARQ connection. Ideal usage is when the connection is first established.								*/
void
	harq_support_conn_info_print (HarqT_Handle conn_handle);

/* This externally callable function prints the state of all HARQ channels corresponding to the incoming HARQ connection.									*/
/* This gives a "snapshot" of the active state of all HARQ channels. The ideal usage is in the context of process diagnostics.								*/
void						
	harq_support_all_channels_of_connection_print (HarqT_Handle conn_handle);

/* Function to register a packet format name for the benefit of "harq information" field's print proc.														*/
void
	harq_support_packet_format_print_proc_register (char* packet_format_name);

/* Function to return the harq_tx_state_info_ptr , the generic pointer for client 	*/
/* specific data structures available in HarqT_Transmission_State, for the 			*/
/* given connection handle and the corresponding harq channel.						*/
void* 
	harq_support_custom_tx_state_info_access_by_handle(HarqT_Handle conn_handle,int harq_channel);

EXTERN_C_END
#endif
