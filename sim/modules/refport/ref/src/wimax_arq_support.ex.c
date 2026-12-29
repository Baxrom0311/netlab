/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/wimax/wimax_arq_support.ex.c (203309 bytes, 5404 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for wimax_attribute_definer.
 */
/** Wimax ARQ Model Suite support package  **/

 
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <opnet.h> 
#include "oms_pr.h"
#include "wimax_support.h"
#include "oms_buffer.h"

/*** 			Global definitions.				***/

/* Pool memory used by the elements in the ARQ	*/
/* retranmission queue.							*/
Pmohandle 			arq_retx_pdu_pmh;
Boolean 			arq_retx_pdu_pool_memory_ready_flag = OPC_FALSE;

/* Pool memory used by the elements in the list	*/
/* of received BSNs.							*/		
Pmohandle 	arq_bsn_list_element_pmh;
Boolean 	arq_bsn_list_element_pool_memory_ready_flag;

/* Pool memory used by the elements in the		*/
/* in-sequence ARQ rx buffer.					*/
Pmohandle 	arq_sdu_list_element_pmh;
Boolean 	arq_sdu_list_element_pool_memory_ready_flag;

/* Pool memory used by the SDU sequence number.	*/
Pmohandle 	arq_sdu_sequence_pmh;
Boolean 	arq_sdu_sequence_pool_memory_ready_flag;

/*** 			External definitions.			***/

/* Pool memory used by the MAC header fields	*/
/* of the PDUs.	(Declared at wimax_support.ex.c)*/
extern Pmohandle 	mac_header_field_pmh;
extern Boolean 		mac_header_field_pool_memory_ready_flag;

extern Cmohandle	wimax_catmem_handle;

#define wimax_arq_rx_buffer_size(_rx_buffer_ptr) 		op_prg_list_size(_rx_buffer_ptr)

/* Field indexes to write/access packet information	*/
/* into the SDU packets.							*/
#define arq_access_sdu_sequence_field_index(_pkptr)		op_pk_fd_max_index(_pkptr)
#define arq_attach_sdu_sequence_field_index(_pkpptr) 	op_pk_fd_max_index(_pkpptr) + 1

/***** Local Prototypes for ARQ functions.	*****/
static void						wimax_arq_rx_buffer_create (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);	

static void						wimax_arq_tx_in_sequence_sdu_process (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* sdu_pkptr, WimaxT_Arq_Sdu_Number* current_sdu_value_ptr);

void*							wimax_arq_sdu_sequence_info_copy_proc (void* sdu_sequence_vptr, size_t PRG_ARG_UNUSED (size));
static void						wimax_arq_tx_sdu_sequence_insert (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* sdu_pkptr);
static void						wimax_arq_sdu_sequence_insert (WimaxT_Arq_Sdu_Number* src_sdu_sequence_ptr, Packet* sdu_pkptr);

static WimaxT_Arq_Sdu_Number* 	wimax_arq_sdu_sequence_remove (Packet* sdu_pkptr);
	
void							wimax_arq_rx_sdu_sequence_update_from_frame (Packet* pkptr, WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
void							wimax_arq_sdu_sequence_update_from_notification (WimaxT_Arq_Sdu_Number* current_sdu_sequence_ptr, WimaxT_Arq_Sdu_Number** notify_sdu_sequence_pptr);

static void						wimax_arq_rx_buffer_sdu_insert (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet* sdu_pkptr, WimaxT_Arq_Sdu_Number *sdu_seq_info_ptr);
static WimaxT_Arq_Sdu_Number*	wimax_arq_rx_buffer_sdu_info_access (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_rx_buffer_next_sdu_remove (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet** sdu_pk_pptr, WimaxT_Arq_Sdu_Number **sdu_info_pptr);

int								wimax_arq_rx_buffer_elem_compare (const void *sdu_elem1_vptr, const void *sdu_elem2_vptr);
static void						wimax_arq_sdu_number_increase (WimaxT_Arq_Sdu_Number* next_sdu_ptr, int delta);
static int						wimax_arq_sdu_number_compare (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr);
static Boolean					wimax_arq_sdu_number_larger_than (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr);
static Boolean					wimax_arq_sdu_number_equal (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr);
static Boolean					wimax_arq_sdu_number_less_than (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr);

static void						wimax_arq_bsn_element_sdu_info_add (WimaxT_Arq_Sdu_Number start, WimaxT_Arq_Sdu_Number end, WimaxT_Arq_Bsn_List_Element* bsn_elem_ptr);

static void						wimax_arq_tx_module_wnd_reset (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
static void						wimax_arq_rx_module_wnd_reset (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_tx_wnd_start_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, int block_count);

static void						wimax_arq_next_sdu_info_init_with_last_sdu (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr);
static void						wimax_arq_next_sdu_info_remainder_update (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr, int removed_size, int removed_blocks);
static void 					wimax_arq_next_sdu_info_get (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr);
static void						wimax_arq_next_sdu_info_reset (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr);
static Boolean					wimax_arq_retx_q_empty (WimaxT_Shaper_Queue_Elem* sq_elem_ptr);
static Packet*					wimax_arq_retx_q_grant_processing (int grant_size_bits, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);

static void						wimax_arq_retx_q_flush (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
static WimaxT_Arq_Retx_Pdu*		wimax_arq_retx_pdu_copy_enqueue (Packet* pdu_ptr, WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
static void						wimax_arq_retx_pdu_destroy (WimaxT_Arq_Retx_Pdu** pdu_pptr);
static WimaxT_Arq_Retx_Pdu*		wimax_arq_retx_pdu_element_create (Packet* pdu_ptr, WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
static void						wimax_arq_retx_q_flush_older_than_wnd_start (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
static void						wimax_arq_retx_q_flush_selective_bitmap_ack (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, OpT_Int64 selective_bitmap_ack);
static void						wimax_arq_retx_q_flush_selective_block_seq_ack (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, OpT_Int64 selective_block_seq_ack);

static Packet*					wimax_arq_data_q_fragment_packing_processing (int grant_size_bits, WimaxT_Shaper_Queue_Elem* sq_elem_ptr,  WimaxT_Data_Plane_Config* data_plane_config_ptr);
static void						wimax_arq_pdu_retry_lifetime_timers_set (WimaxT_Arq_Retx_Pdu* pdu_ptr);
static void 					wimax_sup_seg_buffer_insert (WimaxT_Seg_Buffer* seg_buf_ptr, Packet* sdu_pkptr);

static Boolean					wimax_arq_bsn_greather_than (int bsn_a, int bsn_b);
static Boolean					wimax_arq_bsn_equal (int bsn_a, int bsn_b);	
static Boolean					wimax_arq_bsn_less_than (int bsn_a, int bsn_b);	
static void						wimax_arq_bsn_increment (int* bsn_ptr, int amount);
static int						wimax_arq_bsn_list_continuity_check (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, WimaxT_Mac_Header_Fields* mac_hdr_ptr);
static Boolean					wimax_arq_bsn_list_add (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, WimaxT_Mac_Header_Fields* mac_hdr_ptr);
static int						wimax_arq_bsn_list_size (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_bsn_list_flush (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_bsn_list_print (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_bsn_list_create (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static WimaxT_Arq_Bsn_List_Element*	wimax_arq_bsn_list_access (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, int pos);
static WimaxT_Arq_Bsn_List_Element*	wimax_arq_bsn_list_remove (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, int pos);
static void							wimax_arq_bsn_list_insert_position (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, WimaxT_Arq_Bsn_List_Element* bsn_ptr, int pos);
static WimaxT_Arq_Bsn_List_Element* wimax_arq_bsn_element_create (int start, int count, WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_bsn_element_destroy (WimaxT_Arq_Bsn_List_Element** bsn_elem_pptr);

static void						wimax_arq_ack_timer_schedule (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static Boolean					wimax_arq_ack_timer_is_active (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_ack_timer_set (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void						wimax_arq_ack_send (int bsn_to_ack, WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);

static void						wimax_arq_reset_send (int reset_type, int cid, Objid arq_objid);
static void						wimax_arq_discard_send (int bsn_to_discard, WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);


static Boolean					wimax_arq_sync_loss_timer_is_active (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
static void						wimax_arq_sync_loss_timer_set (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);

static void						wimax_arq_tx_data_pdu_bsn_stat_update (WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr, int pdu_bsn);
static void						wimax_arq_rx_data_pdu_bsn_stat_update (WimaxT_Arq_Rx_Module_Data*	arq_rx_ptr, int pdu_bsn);
static Packet* 					wimax_sup_seg_buffer_remove (WimaxT_Seg_Buffer* seg_buf_ptr, double size_bytes);

static void						wimax_arq_tx_retx_traffic_sent_stat_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* retx_pdu_ptr);
static void						wimax_arq_tx_discard_msg_sent_stat_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* discard_msg_ptr, int bsn_to_discard);
static void						wimax_arq_tx_sync_loss_timer_stat_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
static void						wimax_arq_tx_feedback_msg_sent_stat_update (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet* feedback_msg_ptr, int ack_bsn);
static void						wimax_arq_tx_purge_stat_update (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
static void 					wimax_arq_rx_buffer_destroy (WimaxT_Arq_Rx_Module_Data* arq_module_ptr); 

EXTERN_C_BEGIN
static void						wimax_arq_pdu_retry_timer_process_call (void* pdu_vptr, int PRG_ARG_UNUSED (code));
static void						wimax_arq_pdu_lifetime_timer_process_call (void* pdu_vptr, int PRG_ARG_UNUSED (code));
static void						wimax_arq_pdu_discard_timer_process_call (void* arq_tx_vptr, int PRG_ARG_UNUSED (code));

static void						wimax_arq_ack_timer_call (void* arq_rx_module_data_vptr, int PRG_ARG_UNUSED (code));
static void						wimax_arq_purge_timer_call (void* bsn_elem_vptr, int PRG_ARG_UNUSED (code));
static void						wimax_arq_sync_loss_timer_call (void* arq_tx_vptr, int PRG_ARG_UNUSED (code));

EXTERN_C_END

static void
wimax_arq_rx_buffer_create (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)	
	{
	/** Create the ARQ rx buffer used for in-sequence delivery of SDUs.	**/
	FIN (wimax_arq_rx_buffer_create ());

	/* The ARQ rx buffer is currently represented as a list.	*/
	arq_rx_ptr->rx_buffer_ptr = (WimaxT_Arq_Rx_Buffer *) op_prg_list_create ();
	
	FOUT;
	}

void*
wimax_arq_sdu_sequence_info_copy_proc (void* sdu_sequence_vptr, size_t PRG_ARG_UNUSED (size))
	{
	WimaxT_Arq_Sdu_Number*	sdu_sequence_ptr = (WimaxT_Arq_Sdu_Number *) sdu_sequence_vptr;
	WimaxT_Arq_Sdu_Number*	copy_sdu_sequence_ptr;
	
	FIN (wimax_arq_sdu_sequence_info_copy_proc (<args>));
	
	/* Allocate memory to store the copy.				*/
	copy_sdu_sequence_ptr = (WimaxT_Arq_Sdu_Number *) op_prg_pmo_alloc (arq_sdu_sequence_pmh);
		
	/* Verify that the memory was allocated.			*/
	if (copy_sdu_sequence_ptr == OPC_NIL)
		{
		op_sim_end ("Error in WiMAX ARQ module.", 
					"Unable to allocate memory for copying SDU sequence field.",
					OPC_NIL, OPC_NIL);
		}
	
	/* Make the copy.									*/
	*copy_sdu_sequence_ptr = *sdu_sequence_ptr;

	/* Return the copy.									*/
	FRET (copy_sdu_sequence_ptr);
	}

static void
wimax_arq_tx_sdu_sequence_insert (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* sdu_pkptr)
	{
	FIN (wimax_arq_tx_sdu_sequence_insert ());

	wimax_arq_sdu_sequence_insert (&(arq_tx_ptr->next_sdu), sdu_pkptr);
	
	FOUT;
	}

static void
wimax_arq_sdu_sequence_insert (WimaxT_Arq_Sdu_Number* src_sdu_sequence_ptr, Packet* sdu_pkptr)
	{
	WimaxT_Arq_Sdu_Number*	dest_sdu_sequence_ptr;
		
	FIN (wimax_arq_sdu_sequence_insert ());

	/* Allocate memory to carry the SDU sequence information.	*/	
	dest_sdu_sequence_ptr = (WimaxT_Arq_Sdu_Number *) op_prg_pmo_alloc (arq_sdu_sequence_pmh);
	
	/* Copy the source SDU sequence count.				*/
	*dest_sdu_sequence_ptr = *src_sdu_sequence_ptr;
		
	/* Set the SDU sequence count information in the packet.	*/
	/* Notice that an unamed field is added on the fly to the	*/
	/* higher layer SDU (or packet). It will be removed by the ARQ Rx module*/
	/* before the SDU is sent to the higher layes.				*/
	op_pk_fd_set_ptr (sdu_pkptr, arq_attach_sdu_sequence_field_index(sdu_pkptr), dest_sdu_sequence_ptr, 
		0 /*field size zero*/, wimax_arq_sdu_sequence_info_copy_proc, op_prg_mem_free, sizeof (WimaxT_Arq_Sdu_Number));
		
	FOUT;
	}

static WimaxT_Arq_Sdu_Number* 
wimax_arq_sdu_sequence_remove (Packet* sdu_pkptr)
	{
	WimaxT_Arq_Sdu_Number*	sdu_sequence_ptr;
	
	FIN (wimax_arq_sdu_sequence_remove ());
	
	/* Remove the SDU sequence information from the packet.		*/
	op_pk_fd_get_ptr (sdu_pkptr, arq_access_sdu_sequence_field_index(sdu_pkptr), (void**)&sdu_sequence_ptr); 
	
	FRET (sdu_sequence_ptr);
	}

static void
wimax_arq_tx_in_sequence_sdu_process (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* sdu_pkptr, WimaxT_Arq_Sdu_Number* current_sdu_value_ptr)
	{
	char	msg1[256];
	
	FIN (wimax_arq_tx_in_sequence_sdu_process ());
	
	if (arq_tx_ptr->arq_params_ptr != OPC_NIL && 
		arq_tx_ptr->arq_params_ptr->in_sequence_delivery_enabled == OPC_FALSE)
		FOUT;
	
#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_arq_seq") || op_prg_odb_ltrace_active ("wimax_arq_seq_only"))
		{
		sprintf (msg1, "ARQ TX: SDU sequence count[%d] range[%d] PKID[" SIMC_PK_ID_FMT "]", 
			arq_tx_ptr->next_sdu.count, arq_tx_ptr->next_sdu.range_count,
			op_pk_id (sdu_pkptr));
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
#endif	

	if (current_sdu_value_ptr != OPC_NIL)
		*current_sdu_value_ptr = arq_tx_ptr->next_sdu;
	
	/* Attach the current ARQ TX SDU sequence count to the SDU.	*/
	wimax_arq_tx_sdu_sequence_insert (arq_tx_ptr, sdu_pkptr);
	
	/* Increase the SDU sequence counter.						*/
	wimax_arq_sdu_number_increase (&(arq_tx_ptr->next_sdu), 1);
	
	FOUT;
	}


void
wimax_arq_rx_in_sequence_sdu_process (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet* sdu_pkptr, int output_stream)
	{
	WimaxT_Arq_Sdu_Number*	sdu_sequence_ptr;
	Packet*					sdu_next_pkptr;	
	char					msg1[256];
	
	/** Process the SDU count number. If the just "formed" SDU	**/
	/** is in-sequence, deliver it to higher layers and  check	**/
	/** for any out-of-sequence packets waiting in the rx SDU 	**/
	/** buffer (they may be now in-sequence). If the just 		**/
	/** "formed" SDU is out-of-sequence, store it in the rx SDU	**/
	/** buffer.													**/
	FIN (wimax_arq_rx_in_sequence_sdu_process ());

#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_arq_seq"))
		{
		sprintf (msg1, "In sequence delivery of SDUs [%s]", arq_rx_ptr->arq_params_ptr->in_sequence_delivery_enabled ? "Enabled":"Disabled");
		op_prg_odb_print_major ("ARQ RX:", msg1, OPC_NIL);
		}
#endif
	
	if (arq_rx_ptr->arq_params_ptr != OPC_NIL && 
		arq_rx_ptr->arq_params_ptr->in_sequence_delivery_enabled == OPC_FALSE)
		FOUT;
	
	/*	Remove the SDU sequence information from the SDU packet.	*/ 
	sdu_sequence_ptr = (WimaxT_Arq_Sdu_Number *) wimax_arq_sdu_sequence_remove (sdu_pkptr);
	sdu_next_pkptr = sdu_pkptr;
	
#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_arq_seq")  || op_prg_odb_ltrace_active ("wimax_arq_seq_only"))
		{
		sprintf (msg1, "ARQ RX SDU sequence count[%d] range[%d]   SDU count[%d] range[%d] PKID[" SIMC_PK_ID_FMT "]", 
			arq_rx_ptr->next_sdu.count, arq_rx_ptr->next_sdu.range_count,
			sdu_sequence_ptr->count, sdu_sequence_ptr->range_count,
			op_pk_id (sdu_pkptr));
		op_prg_odb_print_major ("ARQ RX:", msg1, OPC_NIL);
		}
#endif	
	
	/* Evaluate the Tx SDU sequence value.	*/
	if (wimax_arq_sdu_number_equal (&(arq_rx_ptr->next_sdu), sdu_sequence_ptr) ||
		wimax_arq_sdu_number_larger_than (&(arq_rx_ptr->next_sdu), sdu_sequence_ptr))
		{
		/* Since the arriving SDU is in sequence it will be sent	*/
		/* to higher layers. After that check for existing out-of-	*/
		/* sequence SDUs in the Rx buffer. Send the stored SDUs that*/
		/* are now in-sequence.										*/
		while (wimax_arq_sdu_number_equal (&(arq_rx_ptr->next_sdu), sdu_sequence_ptr)||
				wimax_arq_sdu_number_larger_than (&(arq_rx_ptr->next_sdu), sdu_sequence_ptr))
			{
			/* Check if the SDU numbers are equal to send the 	*/
			/* SDU to higher layers. Otherwise destroy the SDU	*/
			/* since it is too old.								*/
			
			if (wimax_arq_sdu_number_equal (&(arq_rx_ptr->next_sdu), sdu_sequence_ptr))
				{
				/* Send the packet to higher layers.		*/			
				op_pk_send (sdu_next_pkptr, output_stream); 
				
#ifndef OPD_NO_DEBUG				
				if (op_prg_odb_ltrace_active ("wimax_arq_seq"))
					{
					op_prg_odb_print_major ("In-sequence SDU", OPC_NIL);
					}
#endif
				
				/* Increase the SDU sequence counter.				*/
				wimax_arq_sdu_number_increase (&(arq_rx_ptr->next_sdu), 1);
				}
			else
				{
				op_pk_destroy (sdu_next_pkptr);

#ifndef OPD_NO_DEBUG				
				if (op_prg_odb_ltrace_active ("wimax_arq_seq"))
					{
					op_prg_odb_print_major ("Old-sequence SDU", OPC_NIL);
					}
#endif
				}
			
			/* The arriving SDU sequence number is expected. 	*/
			/* Destroy the SDU sequence information.			*/
			op_prg_mem_free (sdu_sequence_ptr);

			/* Loop through the in-sequence delivery buffer	*/
			/* to see if there are more SDUs in sequence.	*/
		
			/* Access the next SDU in the buffer.			*/
			sdu_sequence_ptr = wimax_arq_rx_buffer_sdu_info_access (arq_rx_ptr);
			
			if ((sdu_sequence_ptr != OPC_NIL) && ((wimax_arq_sdu_number_equal (&(arq_rx_ptr->next_sdu), sdu_sequence_ptr)) ||
					wimax_arq_sdu_number_larger_than (&(arq_rx_ptr->next_sdu), sdu_sequence_ptr)))
				{
				/* Remove the next SDU.						*/
				wimax_arq_rx_buffer_next_sdu_remove (arq_rx_ptr, &sdu_next_pkptr, &sdu_sequence_ptr);

#ifndef OPD_NO_DEBUG				
				if (op_prg_odb_ltrace_active ("wimax_arq_seq") || op_prg_odb_ltrace_active ("wimax_arq_seq_only"))
					{
					sprintf (msg1, "next ARQ RX SDU sequence count[%d] range[%d]   SDU count[%d] range[%d]", 
						arq_rx_ptr->next_sdu.count, arq_rx_ptr->next_sdu.range_count,
						sdu_sequence_ptr->count, sdu_sequence_ptr->range_count);
					op_prg_odb_print_major ("ARQ RX:", msg1, OPC_NIL);
					}
#endif				
				}
			else
				{
				break;
				}
			}
		}
	else
		{
#ifndef OPD_NO_DEBUG		
		if (op_prg_odb_ltrace_active ("wimax_arq_seq"))
			{
			op_prg_odb_print_major ("Out-of-sequence SDU. Buffer SDU.", OPC_NIL);
			}
#endif		
		/* Out of sequence packet.						*/
		
		/* If out of sequence, store the SDU.			*/
		/* The SDU and the extracted sequence information*/
		/* should be stored.							*/
		wimax_arq_rx_buffer_sdu_insert (arq_rx_ptr, sdu_pkptr, sdu_sequence_ptr);	
		}
		
	FOUT;
	}
	
static void
wimax_arq_rx_buffer_sdu_insert (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet* sdu_pkptr, WimaxT_Arq_Sdu_Number *sdu_seq_info_ptr)
	{
	WimaxT_Arq_In_Sequence_Sdu_Element* new_sdu_elem_ptr;
	
	FIN (wimax_arq_rx_buffer_sdu_insert ());
	
	/* Allocate pool memory for the PDU element.	*/
	new_sdu_elem_ptr = (WimaxT_Arq_In_Sequence_Sdu_Element *) op_prg_pmo_alloc (arq_sdu_list_element_pmh);
	new_sdu_elem_ptr->sdu_seq_info_ptr	 = sdu_seq_info_ptr;	
	new_sdu_elem_ptr->sdu_pkptr		 = sdu_pkptr;
	
	op_prg_list_insert_sorted (arq_rx_ptr->rx_buffer_ptr, new_sdu_elem_ptr, wimax_arq_rx_buffer_elem_compare);

	FOUT;
	}

static WimaxT_Arq_Sdu_Number*
wimax_arq_rx_buffer_sdu_info_access (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	WimaxT_Arq_In_Sequence_Sdu_Element* next_sdu_elem_ptr;

	/** Access the next SDU in the rx SDU buffer (used 	**/
	/** for out-of-sequence SDUs). Only access the SDU	**/
	/** sequence number.								**/
	FIN (wimax_arq_rx_buffer_sdu_info_access ());
	
	if (op_prg_list_size (arq_rx_ptr->rx_buffer_ptr) == 0)
		FRET (OPC_NIL);
	
	next_sdu_elem_ptr = (WimaxT_Arq_In_Sequence_Sdu_Element *) op_prg_list_access (arq_rx_ptr->rx_buffer_ptr, OPC_LISTPOS_HEAD);

	if (next_sdu_elem_ptr == OPC_NIL)
		FRET (OPC_NIL);	
	
	FRET (next_sdu_elem_ptr->sdu_seq_info_ptr);
	}

static void
wimax_arq_rx_buffer_next_sdu_remove (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet** sdu_pk_pptr, WimaxT_Arq_Sdu_Number **sdu_info_pptr)
	{
	WimaxT_Arq_In_Sequence_Sdu_Element* next_sdu_elem_ptr;
	
	FIN (wimax_arq_rx_buffer_next_sdu_remove ());
	
	/* Remove the next SDU element from the Rx buffer.		*/
	next_sdu_elem_ptr = (WimaxT_Arq_In_Sequence_Sdu_Element *) op_prg_list_remove (arq_rx_ptr->rx_buffer_ptr, OPC_LISTPOS_HEAD);

	/* Remove the SDU packet from the buffer element.		*/
	*sdu_pk_pptr = next_sdu_elem_ptr->sdu_pkptr;
	
	/* Remove the SDU sequence information from the buffer	*/
	/* element.												*/
	*sdu_info_pptr = next_sdu_elem_ptr->sdu_seq_info_ptr;
	
	/* Destroy the buffer element.							*/
	op_prg_mem_free (next_sdu_elem_ptr);
	
	FOUT;
	}

int
wimax_arq_rx_buffer_elem_compare (const void *sdu_elem1_vptr, const void *sdu_elem2_vptr)
	{
	WimaxT_Arq_In_Sequence_Sdu_Element* sdu_elem1_ptr = (WimaxT_Arq_In_Sequence_Sdu_Element*) sdu_elem1_vptr;
	WimaxT_Arq_In_Sequence_Sdu_Element* sdu_elem2_ptr = (WimaxT_Arq_In_Sequence_Sdu_Element*) sdu_elem2_vptr;

	FIN (wimax_arq_rx_buffer_elem_compare ());
	
	if (wimax_arq_sdu_number_less_than (sdu_elem1_ptr->sdu_seq_info_ptr, sdu_elem2_ptr->sdu_seq_info_ptr))
		{
		FRET (1);
		}
	else if (wimax_arq_sdu_number_larger_than (sdu_elem1_ptr->sdu_seq_info_ptr, sdu_elem2_ptr->sdu_seq_info_ptr))
		{
		FRET (-1);
		}
	
	/* Both sequence numbers are the same.	*/
	FRET (0);
	}
	
void
wimax_arq_sdu_number_init (WimaxT_Arq_Sdu_Number* next_sdu_ptr)
	{
	/** Initializes SDU counter.		**/
	FIN (wimax_arq_sdu_number_init ());
	
	/* Set both count and range to zero.*/
	next_sdu_ptr->range_count 	= 0;
	next_sdu_ptr->count			= 0;
	
	FOUT;
	}

static void
wimax_arq_sdu_number_increase (WimaxT_Arq_Sdu_Number* next_sdu_ptr, int delta)
	{
	/** Increases a SDU counter. Increase is indicated	**/
	/** by delta. SDU counter wraps around a maximum 	**/
	/** number (WIMAXC_ARQ_SDU_COUNT), this is due to 	**/
	/** the upper limit value an integer can handle.	**/
	/** To make easier comparisons between SDU counters	**/
	/** the counter is compunded by a counter and a 	**/
	/** range counter.									**/
	FIN (wimax_arq_sdu_number_increase ());

	/* Increase the SDU count by delta. Wrap around the maximum	*/
	/* SDU expected value.										*/
	next_sdu_ptr->count = (next_sdu_ptr->count + delta) % WIMAXC_ARQ_MAX_SDU_COUNT;
	
	/* Everytime SDU count returns to zero (due to wrapping), 	*/
	/* count for how many wrapping times.						*/
	/* Keeping count of that facilitates to compare SDU counts,	*/
	/* and to order SDUs based on their count + range_count.	*/
	if (next_sdu_ptr->count == 0)
		next_sdu_ptr->range_count = (next_sdu_ptr->range_count + 1) % WIMAXC_ARQ_MAX_SDU_COUNT;
	
	FOUT;
	}

static int
wimax_arq_sdu_number_compare (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr)
	{
	/** Compare two SDU counters a and b. 			**/
	/** Return 0 if a == b.							**/
	/** Return 1 if a > b.							**/
	/** Return -1 if b > a.							**/
	FIN (wimax_arq_sdu_number_compare ());
	
	if (next_sdu_a_ptr->range_count == next_sdu_b_ptr->range_count)
		{
		/*  Both SDU numbers are in the same wrapping cycle.	*/
		/* Just compare their SDU numbers directly.				*/
		if (next_sdu_a_ptr->count == next_sdu_b_ptr->count)
			{
			/* They are equal.									*/
			FRET (0);
			}
		else if (next_sdu_a_ptr->count > next_sdu_b_ptr->count)
			{
			/* a is larger than b.								*/
			FRET (1);
			}
		else
			{
			/* b is larger than a.								*/			
			FRET (-1);
			}
		}
	else
		{
		/* Now compare the wrapping cycle.						*/
		if (next_sdu_a_ptr->range_count > next_sdu_b_ptr->range_count)
			{
			/* Cycle a is larger than range b, then a is larger.	*/
			FRET (1);
			}
		else
			{
			/* Cycle b is larger than range a, then b is larger.	*/			
			FRET (-1);
			}
		}
			
	FRET (-1);
	}

static Boolean
wimax_arq_sdu_number_larger_than (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr)
	{
	/** Returns OPC_TRUE if SDU counter a is larger than b.	**/
	FIN (wimax_arq_sdu_number_larger_than ());
	
	if (wimax_arq_sdu_number_compare (next_sdu_a_ptr, next_sdu_b_ptr) == 1)
		{
		FRET (OPC_TRUE);
		}
	
	/* Else	*/
	FRET (OPC_FALSE);
	}
	
static Boolean
wimax_arq_sdu_number_equal (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr)
	{
	/** Returns OPC_TRUE if SDU counter a is equal to b.	**/
	FIN (wimax_arq_sdu_number_equal ());
	
	if (wimax_arq_sdu_number_compare (next_sdu_a_ptr, next_sdu_b_ptr) == 0)
		{
		FRET (OPC_TRUE);
		}
	
	/* Else	*/
	FRET (OPC_FALSE);
	}

static Boolean
wimax_arq_sdu_number_less_than (WimaxT_Arq_Sdu_Number* next_sdu_a_ptr, WimaxT_Arq_Sdu_Number* next_sdu_b_ptr)
	{
	/** Returns OPC_TRUE if SDU counter a is less than b.	**/
	FIN (wimax_arq_sdu_number_less_than ());
	
	if (wimax_arq_sdu_number_compare (next_sdu_a_ptr, next_sdu_b_ptr) == -1)
		FRET (OPC_TRUE);
	
	/* Else	*/
	FRET (OPC_FALSE);
	}

static void
wimax_arq_tx_module_wnd_reset (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	
	/** Reset all window values within the ARQ TX module.		**/
	FIN (wimax_arq_tx_module_wnd_reset ());

	/* Reset window start and next BSN values.					*/
	arq_tx_ptr->wnd_start 		= 0;
	arq_tx_ptr->next_bsn_bwr	= 0;
	arq_tx_ptr->next_bsn_bwg	= 0;
	arq_tx_ptr->burst_padding_overhead_bytes = 0;
	
	/* Reset SDU counters.										*/
	wimax_arq_sdu_number_init (&(arq_tx_ptr->next_sdu));
	wimax_arq_sdu_number_init (&(arq_tx_ptr->sdu_to_discard));
	
	/* Reset the information about the SDU that contains the	*/
	/* next BSN for Bandwidth Request window control.			*/
	arq_tx_ptr->next_sdu_bwg_info.total_blocks 			= 0;
	arq_tx_ptr->next_sdu_bwg_info.rem_blocks 			= 0;
	arq_tx_ptr->next_sdu_bwg_info.rem_size				= 0;
	arq_tx_ptr->next_sdu_bwg_info.total_size			= 0;	
	arq_tx_ptr->next_sdu_bwg_info.q_position			= WimaxT_Sdu_Pos_Invalid;
	arq_tx_ptr->next_sdu_bwg_info.sdu_pkptr				= OPC_NIL;

	/* Reset the information about the SDU that contains the	*/
	/* next BSN for Bandwidth Grants window control.			*/
	arq_tx_ptr->next_sdu_bwr_info.total_blocks 			= 0;
	arq_tx_ptr->next_sdu_bwr_info.rem_blocks 			= 0;
	arq_tx_ptr->next_sdu_bwr_info.rem_size				= 0;
	arq_tx_ptr->next_sdu_bwr_info.total_size			= 0;	
	arq_tx_ptr->next_sdu_bwr_info.q_position			= WimaxT_Sdu_Pos_Invalid;
	arq_tx_ptr->next_sdu_bwr_info.sdu_pkptr				= OPC_NIL;

	/* Cancel discard timer.									*/
	op_ev_cancel_if_pending (arq_tx_ptr->discard_evhdl);	

	/* Reset the value of the next BSN to discard.				*/
	arq_tx_ptr->bsn_to_discard = WIMAXC_INVALID_VALUE;
	
	/* The following fields are used by the SYNC LOSS mechanism.*/
	arq_tx_ptr->last_wnd_update_time 	= WIMAXC_TIME_INVALID;
	arq_tx_ptr->last_rcvd_sdu_time 		= WIMAXC_TIME_INVALID;
	
	/* Cancel sync loss timer.									*/
	op_ev_cancel_if_pending (arq_tx_ptr->sync_loss_evhdl);

	/* Reset the lock used by SYNC LOSS mechanism.				*/
	arq_tx_ptr->sync_loss_lock_enabled = OPC_FALSE;
	
	/* Flush all PDUs in the retransmission buffer.				*/
	wimax_arq_retx_q_flush (arq_tx_ptr);
	
	FOUT;
	}

void
wimax_arq_tx_module_info_print (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	char	msg1 [256];
	char	msg2 [256];
	
	/** Display the ARQ TX module current state.		**/
	FIN (wimax_arq_tx_module_info_print ());
	
	/* Verify that the ARQ transmitter module is valid.	*/
	if (arq_tx_ptr == OPC_NIL)
		FOUT;
	
	/* Print a header.									*/
	op_prg_odb_print_major ("TX ARQ Module Status:", OPC_NIL);

	/* Print ARQ TX window configuration/information.	*/	
	sprintf (msg1, "| Window Start  | Next BSN BWR | Next BSN BWG | Window Size  | Block Size  | Retx Time | Lifetime |");
	sprintf (msg2, "| %12d  | %11d  | %11d  | %11d  | %10d  | %9.7f | %8.6f |", 
		arq_tx_ptr->wnd_start, arq_tx_ptr->next_bsn_bwr, arq_tx_ptr->next_bsn_bwg, 
		arq_tx_ptr->arq_params_ptr->wnd_size, arq_tx_ptr->arq_params_ptr->block_size,
		arq_tx_ptr->arq_params_ptr->retry_time_interval_sec, 
		arq_tx_ptr->arq_params_ptr->block_lifetime_interval_sec);
	op_prg_odb_print_minor (msg1, msg2, OPC_NIL);

	/* Print information about the next SDU that contains*/
	/* the next BSN (for Bandwidth Request control).	 */	
	op_prg_odb_print_minor ("Next SDU BWG", OPC_NIL);
	op_prg_odb_print_minor ("| Total Blocks  | Rem Blocks  | Total Size  | Rem Size  | Pos  |", OPC_NIL);
	sprintf (msg1, "| %12d  | %10d  | %10f  |  %8.6f  |  %3d  |",		
		arq_tx_ptr->next_sdu_bwg_info.total_blocks, arq_tx_ptr->next_sdu_bwg_info.rem_blocks,
		arq_tx_ptr->next_sdu_bwg_info.total_size, arq_tx_ptr->next_sdu_bwg_info.rem_size,
		arq_tx_ptr->next_sdu_bwg_info.q_position);
	op_prg_odb_print_minor (msg1, OPC_NIL);

	/* Print information about the next SDU that contains*/
	/* the next BSN (for Bandwidth Grant control).	 	*/	
	op_prg_odb_print_minor ("Next SDU BWR", OPC_NIL);
	op_prg_odb_print_minor ("| Total Blocks  | Rem Blocks  | Total Size  | Rem Size  | Pos  |", OPC_NIL);
	sprintf (msg1, "| %12d  | %10d  | %10f  |  %8.6f  |  %3d  |",		
		arq_tx_ptr->next_sdu_bwr_info.total_blocks, arq_tx_ptr->next_sdu_bwr_info.rem_blocks,
		arq_tx_ptr->next_sdu_bwr_info.total_size, arq_tx_ptr->next_sdu_bwr_info.rem_size,
		arq_tx_ptr->next_sdu_bwr_info.q_position);
	op_prg_odb_print_minor (msg1, OPC_NIL);
	
	FOUT;
	}

void
wimax_arq_rx_module_info_print (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	char	msg1 [256];
	char	msg2 [256];
	
	/** Display the configuration within an ARQ TX module.	**/
	FIN (wimax_arq_rx_module_info_print ());
	
	if (arq_rx_ptr == OPC_NIL)
		FOUT;

	sprintf (msg1, "| Window Start  | Highest BSN  | Window Size  | Block Size  |");
	sprintf (msg2, "| %12d  | %11d  | %11d  | %10d  |", 
		arq_rx_ptr->wnd_start, arq_rx_ptr->highest_bsn, 
		arq_rx_ptr->arq_params_ptr->wnd_size, arq_rx_ptr->arq_params_ptr->block_size);
	
	op_prg_odb_print_minor (msg1, msg2, OPC_NIL);

	FOUT;
	}

void
wimax_arq_tx_module_destroy (WimaxT_Arq_Tx_Module_Data* arq_module_ptr)
	{
	
	/* Destroy the ARQ state at the sending side. */
	FIN (wimax_arq_tx_module_destroy (arq_module_ptr)); 
	
	/* Flush all the elements of the retransmission queue. */
	wimax_arq_retx_q_flush (arq_module_ptr); 
	
	/* Cancel discard timer.									*/
	op_ev_cancel_if_pending (arq_module_ptr->discard_evhdl);	

	/* Cancel sync loss timer.									*/
	op_ev_cancel_if_pending (arq_module_ptr->sync_loss_evhdl);
	
	/* Note: we need not de-allocate the arq_params_ptr, since */
	/* these contain parsed information, and since they are    */
	/* referenced from the service flow, which stays allocated.*/
	
	/* Note: we also need not de-allocate the shaper queue      */
	/* member of the ARQ module, because that is just a back-   */
	/* reference, for ease of access. The shaper queue is de-   */
	/* allocated elsewhere. 									*/
	
	/* Note: we do not attempt to retain a reference to the     */
	/* stat handles we registered for this connection. The stat */
	/* handle (oms) package keeps track of these handles, and   */
	/* if the node ever comes back to the same BS and needs to  */
	/* register the same statistic, the package knows how to    */
	/* retrieve the old handle and return it from the stat      */
	/* registration function. 									*/
	
	/* Finally, de-allocate the over-arching data structure.    */
    op_prg_cmo_dealloc (arq_module_ptr); 
	
	FOUT; 
	}

WimaxT_Arq_Tx_Module_Data*
wimax_arq_tx_module_create (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr;
	char						buffer_label_str [1024];
	
	/** Create and ARQ TX moudle entity for the corresponding	**/
	/** data flow.												**/
	FIN (wimax_arq_tx_module_create ());

	/* Allocate memory for the ARQ module.						*/
	arq_tx_ptr = (WimaxT_Arq_Tx_Module_Data*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Arq_Tx_Module_Data));
	
	/* Prepare a label for this buffer.							*/
	sprintf (buffer_label_str, "WiMAX ARQ TX retransmission buffer: node[%s], cid[%d]", 
		data_plane_info_ptr->node_name_str, service_flow_ptr->cid);
	
	/* Create the buffer.										*/
	arq_tx_ptr->retx_buffer_lptr = op_prg_list_create ();
	
	/* Initialize all window values.							*/
	wimax_arq_tx_module_wnd_reset (arq_tx_ptr);
	
	/* Verify that the ARQ parameters are available.			*/
	if (service_flow_ptr->arq_params_ptr == OPC_NIL)
		wimax_support_error ("ARQ parameters are not available for ARQ module creation.", "(wimax_arq_tx_module_create ())","");
	
	/* Set the ARQ parameters for this connection.				*/
	arq_tx_ptr->arq_params_ptr = service_flow_ptr->arq_params_ptr;
	
	/* Store a reference to the service flow information		*/
	/* associated with this ARQ TX module.						*/
	arq_tx_ptr->service_flow_ptr = service_flow_ptr;

	/* Create the statistics that are to be used by the ARQ TX	*/
	/* module.													*/
	
	/* Note: statistic setup is no longer done here, */
	/* because the statistics are kept on a per      */
	/* service flow basis. 							 */
	
	/* Return a reference to the new ARQ TX module.				*/
	FRET (arq_tx_ptr);
	}

static void
wimax_arq_tx_data_pdu_bsn_stat_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, int pdu_bsn)
	{
	FIN (wimax_arq_data_pdu_bsn_stat_update ());
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (arq_tx_ptr->service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Sent_Pdu_Bsn] ,(double) pdu_bsn);
	
	FOUT;
	}

static void
wimax_arq_rx_data_pdu_bsn_stat_update (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, int pdu_bsn)
	{
	FIN (wimax_arq_data_pdu_bsn_stat_update ());
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (arq_rx_ptr->service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Received_Pdu_Bsn] ,(double) pdu_bsn);
	
	FOUT;
	}

static void
wimax_arq_tx_retx_traffic_sent_stat_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* retx_pdu_ptr)
	{
	double 						pkt_size_bits;
	WimaxT_Service_Flow*		sf_ptr = OPC_NIL; 
	
	FIN (wimax_arq_tx_retx_traffic_sent_stat_update ());
		
	sf_ptr = arq_tx_ptr->service_flow_ptr; 
	
	/* Get the packet size in bits.			*/	
	pkt_size_bits = (double) op_pk_total_size_get (retx_pdu_ptr);
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Bits_Sec], pkt_size_bits);
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Bits_Sec], 0.0);	
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Packets_Sec], 1.0);
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Packets_Sec], 0.0);	

	FOUT;
	}

static void
wimax_arq_tx_discard_msg_sent_stat_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, Packet* discard_msg_ptr, int bsn_to_discard)
	{
	double				pkt_size_bits;	
	WimaxT_Service_Flow*		sf_ptr = OPC_NIL; 
	
	FIN (wimax_arq_tx_discard_msg_sent_stat_update ());
		
	sf_ptr = arq_tx_ptr->service_flow_ptr; 
	
	/* Get the packet size in bits.					*/	
	pkt_size_bits = (double) op_pk_total_size_get (discard_msg_ptr);

	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Bsn] ,(double) (bsn_to_discard));
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Bits_Sec], pkt_size_bits);
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Bits_Sec], 0.0);	
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Packets_Sec], 1.0);
	Oms_Dim_Stat_Write (sf_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Packets_Sec], 0.0);	

	FOUT;
	}

static void
wimax_arq_tx_sync_loss_timer_stat_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	FIN (wimax_arq_tx_retx_traffic_sent_stat_update ());
		
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (arq_tx_ptr->service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Sync_Loss_Timer_Expiration], 1.0);

	FOUT;
	}

static void
wimax_arq_tx_feedback_msg_sent_stat_update (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet* feedback_msg_ptr, int ack_bsn)
	{
	double						pkt_size_bits;
	WimaxT_Service_Flow*		sf_ptr = OPC_NIL; 
	
	FIN (wimax_arq_tx_feedback_msg_sent_stat_update ());
	
	sf_ptr = arq_rx_ptr->service_flow_ptr; 
	
	/* Get the packet size in bits.					*/	
	pkt_size_bits = (double) op_pk_total_size_get (feedback_msg_ptr);
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Bsn] ,(double) (ack_bsn));
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Bits_Sec], pkt_size_bits);
	Oms_Dim_Stat_Write (sf_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Bits_Sec], 0.0);	
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (sf_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Packets_Sec], 1.0);
	Oms_Dim_Stat_Write (sf_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Packets_Sec], 0.0);	

	FOUT;
	}

static void
wimax_arq_tx_purge_stat_update (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	FIN (wimax_arq_tx_purge_stat_update ());
	
	/* Write the statistic.							*/
	Oms_Dim_Stat_Write (arq_rx_ptr->service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Purge_Timer_Expiration] , 1.0);
	
	FOUT;
	}

static void
wimax_arq_rx_module_wnd_reset (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	/** Re-initialize the ARQ RX window values.			**/
	FIN (wimax_arq_rx_module_wnd_reset ());
	
	/* Reset the ARQ RX module window values.			*/
	arq_rx_ptr->wnd_start 		= 0;
	arq_rx_ptr->highest_bsn		= 0;
	
	/* Cancel the ARQ feedback timer (if any).			*/
	op_ev_cancel_if_pending (arq_rx_ptr->arq_feedback_timer_evhdl);
	
	/* Flush the list of received BSNs.					*/
	wimax_arq_bsn_list_flush (arq_rx_ptr);
	
	/* Reset SDU counters.										*/
	wimax_arq_sdu_number_init (&(arq_rx_ptr->next_sdu));

	FOUT;
	}

void
wimax_arq_system_init (void)
	{
	/** Initialize global settings for ARQ mechanism.				**/
	FIN (wimax_arq_system_init ());
	
	/* Check if the pool memory has not been initialized.			*/	
	if (!arq_retx_pdu_pool_memory_ready_flag)
		{
		/* Create the pool memory handler for retransmission PDUs.	*/
		arq_retx_pdu_pmh = op_prg_pmo_define ("WiMax ARQ retransmission queue elements", sizeof (WimaxT_Arq_Retx_Pdu), 1024);		
		
		/* The pooled memory handler should be created just once.	*/	
		arq_retx_pdu_pool_memory_ready_flag = OPC_TRUE;
		}
	
	/* Check if the pool memory has not been initialized.			*/	
	if (!arq_bsn_list_element_pool_memory_ready_flag)
		{
		/* Create the pool memory handler for retransmission PDUs.	*/
		arq_bsn_list_element_pmh = op_prg_pmo_define ("WiMax ARQ received BSNs list elements", sizeof (WimaxT_Arq_Bsn_List_Element), 1024);		
		
		/* The pooled memory handler should be created just once.	*/	
		arq_bsn_list_element_pool_memory_ready_flag = OPC_TRUE;
		}
	
	if (!arq_sdu_list_element_pool_memory_ready_flag)
		{
		/* Create the pool memory handler for retransmission PDUs.	*/
		arq_sdu_list_element_pmh = op_prg_pmo_define ("WiMax ARQ received SDUs (out-of-sequence)", sizeof (WimaxT_Arq_In_Sequence_Sdu_Element), 1024);		
		
		/* The pooled memory handler should be created just once.	*/	
		arq_sdu_list_element_pool_memory_ready_flag	 = OPC_TRUE;
		}

	if (!arq_sdu_sequence_pool_memory_ready_flag)
		{
		/* Create the pool memory handler for retransmission PDUs.	*/
		arq_sdu_sequence_pmh = op_prg_pmo_define ("WiMax ARQ SDU sequence number", sizeof (WimaxT_Arq_Sdu_Number), 1024);		
		
		/* The pooled memory handler should be created just once.	*/	
		arq_sdu_sequence_pool_memory_ready_flag	 = OPC_TRUE;
		}
	
	FOUT;
	}

static void
wimax_arq_rx_buffer_destroy (WimaxT_Arq_Rx_Module_Data* arq_module_ptr)
	{
	int						num_elem; 
	int 					i; 
	Packet* 				sdu_pkptr; 
	WimaxT_Arq_Sdu_Number*	sdu_sequence_ptr; 
	List*					list_ptr; 
	WimaxT_Arq_Rx_Buffer*	rx_buffer_ptr; 
	
	/* Destroy the ARQ buffer at the receiver. */
	FIN (wimax_arq_rx_buffer_destroy (arq_module_ptr)); 

	rx_buffer_ptr = arq_module_ptr->rx_buffer_ptr; 
	if (OPC_NIL == rx_buffer_ptr) FOUT; 
	
	num_elem = wimax_arq_rx_buffer_size(rx_buffer_ptr); 
	
	for (i = 0; i < num_elem; i++)
		{
		/* Take out each element, one by one. */
		wimax_arq_rx_buffer_next_sdu_remove (arq_module_ptr, &sdu_pkptr, &sdu_sequence_ptr); 
		
		op_pk_destroy (sdu_pkptr); 
		op_prg_mem_free (sdu_sequence_ptr); 
		}
	
	/* The WimaxT_Arq_Rx_Buffer type hides an ordinary list. */
	/* So, at destruction, force it to show its true colors. */
	list_ptr = (List*) rx_buffer_ptr; 
	op_prg_list_free (list_ptr); 
	op_prg_mem_free (list_ptr); 
	
	FOUT; 
	}


void
wimax_arq_rx_module_destroy (WimaxT_Arq_Rx_Module_Data* arq_module_ptr)
	{
	/* Destroy the ARQ receiver module. */
	FIN (wimax_arq_rx_module_destroy (rx_module_ptr)); 
	
	/* Cancel pending event. */
	op_ev_cancel_if_pending (arq_module_ptr->arq_feedback_timer_evhdl); 
	
	/* Flush and destroy the list of BSNs */
	wimax_arq_bsn_list_flush (arq_module_ptr);
	op_prg_list_free (arq_module_ptr->rx_bsn_lptr); 
	op_prg_mem_free (arq_module_ptr->rx_bsn_lptr); 
	
	/* Destroy buffer and its contents. */
	wimax_arq_rx_buffer_destroy (arq_module_ptr); 
	
	/* Note: the service flow reference that is a member */
	/* of the ARQ receiver module structure is not used  */
	/* to free the memory of the service flow. The       */
	/* service flow persists in its allocated memory,    */
	/* beyond the cleanup of the connection state. 		 */
	
	/* Finally, destroy the overall structure. */
	op_prg_cmo_dealloc (arq_module_ptr); 
	
	FOUT; 
	}


WimaxT_Arq_Rx_Module_Data*
wimax_arq_rx_module_create (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* PRG_ARG_UNUSED(data_plane_info_ptr))
	{
	WimaxT_Arq_Rx_Module_Data*	arq_rx_ptr;
											 
	/**	Creates the ARQ RX module at the destination side	**/
	/** of a given ARQ connection.							**/
	FIN (wimax_arq_rx_module_create ());

	/* Allocate memory for the ARQ module.					*/
	arq_rx_ptr = (WimaxT_Arq_Rx_Module_Data*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Arq_Rx_Module_Data));

	if (service_flow_ptr->arq_params_ptr == OPC_NIL)
		wimax_support_error ("ARQ parameters are not available for ARQ RX module creation.", "(wimax_arq_rx_module_create())","");
	
	/* Set the ARQ parameters for this connection.			*/
	arq_rx_ptr->arq_params_ptr	= service_flow_ptr->arq_params_ptr;					

	/* Store a reference to the service flow that this ARQ	*/
	/* RX module is associated with.						*/
	arq_rx_ptr->service_flow_ptr = service_flow_ptr;	
	
	/* Initialize all ARQ RX window values.					*/
	wimax_arq_rx_module_wnd_reset (arq_rx_ptr);

	/* Create the list to store BSNs received out of 		*/
	/* sequence.											*/
	wimax_arq_bsn_list_create (arq_rx_ptr);
	
	/* Create the rx buffer used for in-sequence delivery.	*/
	wimax_arq_rx_buffer_create (arq_rx_ptr);	
	
	/* Note: statistic setup is no longer done here, */
	/* because the statistics are kept on a per      */
	/* service flow basis. 							 */
	
	FRET (arq_rx_ptr);
	}

int
wimax_arq_higher_layer_sdu_bwr_size_compute (WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	int 						bwr_estimated_size;
	WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr;
	int							available_wnd_blocks;
	int							requested_size;
	int							wnd_limit;
	
	/** Computing the estimated size of a BWR when ARQ is enabled	*/
	/* on a given connection.										*/
	/* Input: 	SDU size 											*/
	/* 			Tx element											*/ 
	/* Output:	Estimated BWR size in bytes.									*/
	/* 			A zero value returned, indicates that the BWR cannot*/
	/* 			be genreated. The BWR generation is limited by the	*/
	/* 			ARQ TX window.										*/
	FIN (wimax_arq_higher_layer_sdu_bwr_size_compute ());

	/* Obtain the ARQ Tx module.									*/
	arq_tx_ptr = wimax_sup_arq_tx_module_data_get_from_sq(sq_elem_ptr);

	/* If the next BSN (BWR) is behind the window start, updated it	*/
	/* to the window start.											*/
	if 	(wimax_arq_bsn_greather_than(arq_tx_ptr->wnd_start, arq_tx_ptr->next_bsn_bwr))
		{
		/* If the window start is greather than the next BSN		*/
		/* update the next BSN value to the window start.			*/
		arq_tx_ptr->next_bsn_bwr = arq_tx_ptr->wnd_start;
		}
		
	/* If the next BSN (for BWR) has already reached the end of the	*/
	/* trasnmission window, BWR must not be sent (e.g. indicate zero*/
	/* size).														*/
	if (wimax_arq_bsn_equal (arq_tx_ptr->next_bsn_bwr, ((arq_tx_ptr->wnd_start + arq_tx_ptr->arq_params_ptr->wnd_size) % ARQ_BSN_MODULUS)) ||
		wimax_arq_bsn_greather_than (arq_tx_ptr->next_bsn_bwr, ((arq_tx_ptr->wnd_start + arq_tx_ptr->arq_params_ptr->wnd_size) % ARQ_BSN_MODULUS)))
		FRET (0);
	
	/* It is expected that the SDU in the tail of the queue	is the 	*/
	/* one about to be processed.									*/
	
	/* No partial SDUs (partially pending of BWR) are expected here,*/
	/* that may happen only when generating BWRs due to reception	*/
	/* of ACK messages.												*/
	wimax_arq_next_sdu_info_init_with_last_sdu (&(arq_tx_ptr->next_sdu_bwr_info), sq_elem_ptr);

	/* Get the current window limit.								*/
	wnd_limit = (arq_tx_ptr->wnd_start + arq_tx_ptr->arq_params_ptr->wnd_size - 1) % ARQ_BSN_MODULUS;

	/* Compute the number of blocks available in the Tx window.		*/		
	
	/* The BSN indicated by the next BSN is more recent than the 	*/
	/* wnd_start (previous if() check). Now, evaluate the actual 	*/
	/* numbers (not consdering the wraping).						*/
	if (arq_tx_ptr->next_bsn_bwr > wnd_limit)
		{
		/* This means that the window is wraping around	the MAX BSN	*/
		/* number allowed.											*/
		
		/* Get the number of blocks available within this window .	*/
		/* This is the remaining blocks between the window start and*/
		/* the max BSN value (ARQ_BSN_MODULUS), plus the value of 	*/
		/* the BSN at the limit of the window.						*/	
		available_wnd_blocks = (ARQ_BSN_MODULUS - arq_tx_ptr->next_bsn_bwr) + wnd_limit + 1;
		}
	else
		{
		/* Get the number of blocks available within this window .	*/		
		available_wnd_blocks	= wnd_limit + 1 - arq_tx_ptr->next_bsn_bwr;
		}

	/* Check if the total number of block in this SDU is less than	*/
	/* the available blocks in the window.							*/
	if (arq_tx_ptr->next_sdu_bwr_info.rem_blocks <= available_wnd_blocks)
		{
		/* There are enough available blocks to serve the entire	*/
		/* SDU.														*/
		
		/* Increase the next BSN counter for BWR. Increase it by 	*/
		/* the total number of blocks in the SDU.					*/
		wimax_arq_bsn_increment (&(arq_tx_ptr->next_bsn_bwr), arq_tx_ptr->next_sdu_bwr_info.total_blocks);
		
		/* The requested size in bytes should correspond to the	 	*/
		/* number of blocks times the block size.					*/
		/* Requested size is in bytes.								*/
		/* Notice that the requested size is a multiple of the ARQ	*/
		/* block size. So, it may be bigger than the exact size of	*/
		/* the SDU, due that the last block of the SDU may be 		*/
		/* smaller than an ARQ block. This is implemented this way	*/
		/* so this bandwidth request can be use by any other SDU	*/
		/* with an equal number of blocks than this SDU (eventough	*/
		/* the actual size in bytes may be sligthlty different. This*/
		/* avoids the posibiliy of fragmentation for packets with	*/
		/* same size in blocks.										*/
		requested_size = arq_tx_ptr->next_sdu_bwr_info.total_blocks * arq_tx_ptr->arq_params_ptr->block_size;
		
		/* The next SDU information is updated to the next expected */
		/* SDU, which is currently not in the system. Then size 	*/
		/* values are reset, just the next position is kept.		*/	
		wimax_arq_next_sdu_info_get	(&(arq_tx_ptr->next_sdu_bwr_info), sq_elem_ptr);	
		}
	else
		{
		/* Available blocks are not enough to serve the entire SDU.	*/
		
		/* The BWR size is not for the entire SDU. Just a partial 	*/
		/* number of blocks is accounted. This restriction exists	*/
		/* because the Tx window limit is just reached.				*/ 
		wimax_arq_bsn_increment (&(arq_tx_ptr->next_bsn_bwr), available_wnd_blocks);
		
		/* Compute the BWR size based on the number of blocks.		*/
		requested_size = available_wnd_blocks * arq_tx_ptr->arq_params_ptr->block_size;
		
		/* The next SDU information stays with the current SDU, 	*/
		/* just update the remainder size and blocks (blocks in the	*/
		/* SDU for which no BWR has been generated.					*/
		wimax_arq_next_sdu_info_remainder_update (&(arq_tx_ptr->next_sdu_bwr_info), requested_size, available_wnd_blocks);
		}
			
	/* The estimated size of the BWR accounts for the part of the 	*/
	/* SDU (blocks) that are allowed to be transmitted,plus the		*/
	/* MAC overhead (generic MAC + subheader).						*/
	/* The fragmentation subheader overhead is always included so	*/
	/* this BWR can be used by any fragment of a data SDU.			*/
	bwr_estimated_size = requested_size + WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES + MAC_HEADER_SIZE_BYTES + WIMAXC_MAC_CRC32_OVERHEAD_BYTES + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BYTES + arq_tx_ptr->arq_params_ptr->block_size;
		
	/* Return the estimated BWR size.								*/
	FRET (bwr_estimated_size);
	}

static void
wimax_arq_next_sdu_info_init_with_last_sdu (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	Packet* sdu_pkptr;
	double	insertion_time;
	int		pos;	
	WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr;
	
	/** Initialize the information about the next SDU, with the 	**/
	/** packet located at the tail of the data queue.				**/
	FIN (wimax_arq_next_sdu_info_init_with_last_sdu ());
	
	/* Get the position of the SDU at the tail of the buffer.		*/
	pos = (int) oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer) - 1;
	
	/* Access the last SDU.											*/			
	sdu_pkptr = (Packet *) oms_buffer_access (sq_elem_ptr->queue_ptr->buffer, pos, &insertion_time);
	
	/* Sanity check, there should be an SDU.						*/
	if (sdu_pkptr != OPC_NIL)
		{
		/* Obtain the ARQ TX module if this connection.				*/
		arq_tx_ptr = wimax_sup_arq_tx_module_data_get_from_sq(sq_elem_ptr);		
		
		/* Fill the next SDU information.							*/
		sdu_info_ptr->total_size 			= (double) op_pk_total_size_get (sdu_pkptr) / 8; /* Size converted to bytes.	*/
		sdu_info_ptr->rem_size 				= sdu_info_ptr->total_size;
		sdu_info_ptr->total_blocks			= (int) ceil (sdu_info_ptr->total_size / arq_tx_ptr->arq_params_ptr->block_size);
		sdu_info_ptr->rem_blocks			= sdu_info_ptr->total_blocks;
		sdu_info_ptr->q_position 			= pos;
		sdu_info_ptr->sdu_pkptr 			= sdu_pkptr;

#ifndef OPD_NO_DEBUG		
		/* DEBUG trace.												*/
		if (op_prg_odb_ltrace_active ("wimax_sdu"))
			{
			char msg1[256];
			
			sprintf (msg1, "SDU: size[%.0f]  rem_size [%.0f]  blocks[%d]  rem_blocks[%d]  pos[%d]", 
				sdu_info_ptr->total_size, sdu_info_ptr->rem_size, sdu_info_ptr->total_blocks,
				sdu_info_ptr->rem_blocks, sdu_info_ptr->q_position);
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
#endif	
		}
	else
		{
		/* Invalid SDU or empty data Q.								*/
		wimax_arq_next_sdu_info_reset (sdu_info_ptr);
		}
	
	FOUT;
	}

static void
wimax_arq_next_sdu_info_init_by_index (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr, int pos, WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	Packet* sdu_pkptr;
	double	insertion_time;
	WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr;
	
	/** Reads the information about the SDU at the positon	**/
	/** indicated.											**/
	FIN (wimax_arq_next_sdu_info_init_by_index ());
	
	/* Access the SDU at position pos.						*/
	sdu_pkptr = (Packet *) oms_buffer_access (sq_elem_ptr->queue_ptr->buffer, pos, &insertion_time);
	
	/* Verify that the SDU is valid.						*/	
	if (sdu_pkptr != OPC_NIL)
		{
		/* Access the ARQ TX module.						*/	
		arq_tx_ptr = wimax_sup_arq_tx_module_data_get_from_sq(sq_elem_ptr);
		
		/* Read this SDU information.						*/
		sdu_info_ptr->total_size 			= (double) op_pk_total_size_get (sdu_pkptr) / 8.0; /* Size converted to bytes.*/		
		sdu_info_ptr->rem_size 				= sdu_info_ptr->total_size;
		sdu_info_ptr->total_blocks			= (int) ceil (sdu_info_ptr->total_size / (double) arq_tx_ptr->arq_params_ptr->block_size);
		sdu_info_ptr->rem_blocks			= sdu_info_ptr->total_blocks;
		sdu_info_ptr->q_position 			= pos;
		sdu_info_ptr->sdu_pkptr 			= sdu_pkptr;
		
#ifndef OPD_NO_DEBUG
		/* DEBUG trace.										*/		
		if (op_prg_odb_ltrace_active ("wimax_sdu"))
			{
			char msg1[256];
			
			sprintf (msg1, "SDU: size[%.0f]  rem_size [%.0f]  blocks[%d]  rem_blocks[%d]  pos[%d]", 
				sdu_info_ptr->total_size, sdu_info_ptr->rem_size, sdu_info_ptr->total_blocks,
				sdu_info_ptr->rem_blocks, sdu_info_ptr->q_position);
			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
#endif		
		}
	else
		{
		/* Invlid SDU or data Q empty.						*/
		wimax_arq_next_sdu_info_reset (sdu_info_ptr);
		}
	
	FOUT;
	}

static void 
wimax_arq_next_sdu_info_get (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	/** Based on the state of the current SDU, read the 		**/
	/** infomration of the next SDU in the data queue.			**/
	FIN (wimax_arq_next_sdu_info_get ());
	
	if (sdu_info_ptr->q_position == WimaxT_Sdu_Pos_Invalid)
		{
		/* In case where the current queue position of the sdu_info */
		/* is invalid, it indicates that we need to start from the  */
		/* head of the list.                                        */
		wimax_arq_next_sdu_info_init_by_index (sdu_info_ptr, OmsC_Buffer_Position_Head, sq_elem_ptr);
		}
	else
		{
		/* Access the information of the next SDU given the current	*/
		/* SDU position.											*/
		wimax_arq_next_sdu_info_init_by_index (sdu_info_ptr, sdu_info_ptr->q_position + 1, sq_elem_ptr);
		}

	FOUT;
	}

static void
wimax_arq_next_sdu_info_reset (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr)
	{
	/** Initialize the state of the SDU information.		**/
	FIN (wimax_arq_next_sdu_info_reset ());
	
	/* Set all fields to invalid values.					*/
	sdu_info_ptr->total_size 			= WIMAXC_INVALID_VALUE;
	sdu_info_ptr->rem_size 				= WIMAXC_INVALID_VALUE;
	sdu_info_ptr->total_blocks 			= WIMAXC_INVALID_VALUE;
	sdu_info_ptr->rem_blocks 			= WIMAXC_INVALID_VALUE;
	sdu_info_ptr->q_position 			= WimaxT_Sdu_Pos_Invalid;
	sdu_info_ptr->sdu_pkptr 			= OPC_NIL;
	
	FOUT;
	}

static void
wimax_arq_next_sdu_info_remainder_update (WimaxT_Arq_Next_Sdu_Info* sdu_info_ptr, int removed_size, int removed_blocks)
	{
	/** Computes the remaining size (in blocks and 		**/
	/** bytes).	Substracts the removed size and blocks.	**/
	FIN (wimax_arq_next_sdu_info_remainder_update ());
	
	/* Reduce the size as indicated by the arguments.	*/
	sdu_info_ptr->rem_size 				-= removed_size;
	sdu_info_ptr->rem_blocks 			-= removed_blocks;
	
	FOUT;
	}

Packet*
wimax_arq_grant_processing (int grant_size_bits, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	WimaxT_Arq_Retx_Pdu*	 	arq_pdu_element_ptr;
	WimaxT_Mac_Header_Fields*	mac_header_field_ptr;
	Packet*						mac_pdu_pkptr;	
	
	/** Process the grants assigned to an ARQ-enabled		**/
	/** connection.											**/
	FIN (wimax_arq_grant_processing ());
	
	/* If this ARQ TX module has been locked due to and 	*/
	/* ongoing reset procedure, exit.						*/
	if (sq_elem_ptr->arq_tx_module_data_ptr->sync_loss_lock_enabled == OPC_TRUE)
		FRET (OPC_NIL);
		
	/* First process the retranmission Q (if not empty).	*/
	/* If a retransmission PDU is found (that fits the 		*/
	/* grant), it will use the grant and the data queue will*/
	/* not be serviced.										*/
	if (wimax_arq_retx_q_empty (sq_elem_ptr) || (mac_pdu_pkptr = wimax_arq_retx_q_grant_processing (grant_size_bits, sq_elem_ptr, data_plane_config_ptr)) == OPC_NIL)
		{
		/* Either the retransmission Q is empty or no retx	*/
		/* PDU could fit into the current grant, or all the */
		/* PDUs in the retranmission buffer are in 			*/
		/* "outstainding" state (it means no need to		*/
		/* retransmission, yet).							*/
		
		/* Assign the grant to the data Q. Extract as many	*/
		/* ARQ blocks possible out of the DATA Q, and build	*/
		/* the corresponding PDU packet.					*/
		mac_pdu_pkptr = wimax_arq_data_q_fragment_packing_processing (grant_size_bits, sq_elem_ptr, data_plane_config_ptr);
		
		/* Check if a MAC PDU was succesfully created.		*/
		if (mac_pdu_pkptr != OPC_NIL)
			{
			/* Keep a copy of the PDU in the retransmission	*/
			/* buffer. Besides the copy the state of the 	*/
			/* PDU should be kept.							*/	
			arq_pdu_element_ptr = wimax_arq_retx_pdu_copy_enqueue (mac_pdu_pkptr, sq_elem_ptr->arq_tx_module_data_ptr);
			
			/* Schedule the ARQ block timers associated 	*/
			/* with all ARQ blocks within the PDU stored for*/
			/* retransmission.								*/
			wimax_arq_pdu_retry_lifetime_timers_set (arq_pdu_element_ptr);
			}
		}

	if (mac_pdu_pkptr != OPC_NIL)
		{
		/* Access the MAC header information.						*/
		op_pk_nfd_access (mac_pdu_pkptr, "MAC Header", &mac_header_field_ptr); 		
	
		/* Write the BSN number into an statistic panel.		*/
		wimax_arq_tx_data_pdu_bsn_stat_update (sq_elem_ptr->arq_tx_module_data_ptr, 
			(mac_header_field_ptr->bsn_start + mac_header_field_ptr->bsn_count - 1) % ARQ_BSN_MODULUS);
		}

	/* Return the PDU that will be using the grant.			*/
	FRET (mac_pdu_pkptr);
	}

static Boolean
wimax_arq_retx_q_empty (WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	/** Check if the number of elements in the	 	*/
	/* retransmission queue of the transmitter is	*/
	/* zero. If so, it returns OPC_TRUE. Otherwise	*/
	/* OPC_FALSE is returned.						*/
	FIN (wimax_arq_retx_q_empty ());

	/* Check if the retransmission queue has zero 	*/
	/* elements.									*/
	if (op_prg_list_size (sq_elem_ptr->arq_tx_module_data_ptr->retx_buffer_lptr) == 0)
		FRET (OPC_TRUE);
		
	FRET (OPC_FALSE);
	}

static void
wimax_arq_retx_q_flush (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	WimaxT_Arq_Retx_Pdu*	retx_pdu_ptr;
	int						list_size;
	int						index;
	
	/** Flushes all elements in the retransmission queue	**/
	/** of the ARQ TX module.								**/
	FIN (wimax_arq_retx_q_flush ());

	/* Obtain the size of the retransmission queue.			*/
	list_size = op_prg_list_size (arq_tx_ptr->retx_buffer_lptr);
	
	/* Loop through the entire list, removing all 			*/
	/* retransmission PDU elements, and deallocating the 	*/
	/* memory.												*/
	for (index = 0; index < list_size; index++)
		{
		/* Remove the next rettransmission queue element.	*/
		retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_remove (arq_tx_ptr->retx_buffer_lptr, OPC_LISTPOS_HEAD);
		
		/* Destroy the retransmission queue element. All	*/
		/* memory and timers associated with it will be		*/
		/* destroyed/canceled.								*/
		wimax_arq_retx_pdu_destroy (&retx_pdu_ptr);
		}
	
	FOUT;
	}

static void
wimax_arq_retx_q_flush_older_than_wnd_start (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	WimaxT_Arq_Retx_Pdu*	retx_pdu_ptr;
	int						list_size;
	int						index;
	
	/** Flushes all elements in the retransmission queue	**/
	/** of the ARQ TX module.								**/
	FIN (wimax_arq_retx_q_flush_older_than_wnd_start (arq_tx_ptr));

	/* Obtain the size of the retransmission queue.			*/
	list_size = op_prg_list_size (arq_tx_ptr->retx_buffer_lptr);
	
	/* Loop through the entire list, removing all 			*/
	/* retransmission PDU elements, and deallocating the 	*/
	/* memory.												*/
	for (index = 0; index < list_size; index++)
		{
		/* Remove the next rettransmission queue element.	*/
		retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_access (arq_tx_ptr->retx_buffer_lptr, OPC_LISTPOS_HEAD);

		/* If the last BSN within this PDU is older than the current*/
		/* ARQ window start, then do not retransmit and tag the PDU	*/
		/* as discarded instead.									*/
		if (wimax_arq_bsn_greather_than (retx_pdu_ptr->arq_tx_ptr->wnd_start, retx_pdu_ptr->intital_bsn))
			{
			/* The BSNs within this PDU were already ACKed. Change	*/
			/* the state of the PDU to discarded.					*/
		
			/* Remove the next rettransmission queue element.	*/
			retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_remove (arq_tx_ptr->retx_buffer_lptr, OPC_LISTPOS_HEAD);
		
			/* Destroy the retransmission queue element. All	*/
			/* memory and timers associated with it will be		*/
			/* destroyed/canceled.								*/
			wimax_arq_retx_pdu_destroy (&retx_pdu_ptr);
			}
		else
			{
			FOUT;
			}
		}
	
	FOUT;
	}

static void
wimax_arq_retx_q_flush_selective_bitmap_ack (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, OpT_Int64 selective_ack_map)
	{
	int				selective_bsn;
	int				bit_pos = 63;
	
	FIN (wimax_arq_retx_q_flush_selective_bitmap_ack ());
	
	/* At this point, the transmitter window start has been updated to the cumulative BSN ack value.				*/
	/* ith bit in the selective bitmap ACK (if set to 1) from the left indicates the ith BSN after 					*/
	/* the window start that the receiver has acknowledged.															*/
	
	/* Now find the bits that are set to 1 in the selective_ack_map. 												*/
	while (bit_pos >= 0)
		{
		OpT_Int64				internal_var = 1;
		OpT_Int64				tmp_var = selective_ack_map;
		WimaxT_Arq_Retx_Pdu*	retx_pdu_ptr;	
		
		internal_var = (internal_var << bit_pos);
		tmp_var = tmp_var & internal_var;
		
		/* Initialize the variable selective_bsn. This variable records the BSN that has been acked by selective MAP.	*/
		selective_bsn = arq_tx_ptr->wnd_start - 1;
		
		if (tmp_var == internal_var)
			{
			int			index, list_size;
			Boolean		found_retransmitted_pdu = OPC_FALSE;
			
			/* There is a match...this BSN has been selectively acked.												*/
			wimax_arq_bsn_increment (&selective_bsn, 64-bit_pos);
			
			/* Find this BSN in the transmitter retransmission list and destroy it correspondingly.					*/
			list_size = op_prg_list_size (arq_tx_ptr->retx_buffer_lptr);
			
			/* find this BSN in the retransmission list and destroy it.												*/
			for (index = 0; index < list_size; index++)
				{
				retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_access (arq_tx_ptr->retx_buffer_lptr, index);
				
				/* If the initial_bsn matches with the selective ACK bit, it is enough to discard the entire PDU.	*/
				if (retx_pdu_ptr->intital_bsn == selective_bsn)
					{
					/* Remove the next rettransmission queue element.	*/
					retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_remove (arq_tx_ptr->retx_buffer_lptr, index);
					
					/* IMPORTANT LOGIC: We know that the contiguity represented by the receiver element is at least as large as this transmitted element.	*/
					/* Receiver element contiguity could be larger representing multiple retransmitted PDUs. In any case, we know that we can safely skip	*/
					/* over the next few bits as represented by this retransmitted PDU. We will skip "count" bits representing the contiguity of 			*/
					/* transmitted element.																													*/		
					bit_pos -= retx_pdu_ptr->bsn_count;
					
					/* Destroy the retransmission queue element. All	*/
					/* memory and timers associated with it will be		*/
					/* destroyed/canceled.								*/
					wimax_arq_retx_pdu_destroy (&retx_pdu_ptr);
					
					/* We found a PDU, so set a flag.					*/
					found_retransmitted_pdu = OPC_TRUE;
					break;
					}
				}
			
			/* It is possible we did not find a retransmitted PDU. This can occur if the receiver keeps acking the same PDU again and again.	*/
			/* In that case, simply skide over to the next bit. We will unfortunately have to examine all bits as in the absence of a PDU,		*/
			/* there is no memory of how many contiguous bits to skip to save the processing time.												*/
			if (!found_retransmitted_pdu)
				bit_pos -= 1;
			}
		else
			{
			/* Decrement the bit_pos by 1 only.	We will examine the next bit	*/
			bit_pos -= 1;
			}
		}
			
	FOUT;
	}

static void
wimax_arq_retx_q_flush_selective_block_seq_ack (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, OpT_Int64 selective_block_seq_ack)
	{
	OpT_Int64			temp_var = 65535; /* All 1's for a 16-bit integer.	*/
	OpT_Int16			block_seq_map [4];
	int					i;
	int					contiguous_ranges = 0;
	int					last_acked_bsn [9];
	Boolean				last_range_is_nack = OPC_FALSE;
	
	FIN (wimax_arq_retx_q_flush_selective_block_seq_ack ());
	
	/* The block sequence ACK can carry up to 8 potential ranges (default OPNET) and each range is either acked or nacked.	*/
	/* If a particular range is acked, we will find it in the transmitter retransmitted PDU list and destroy those PDUs.	*/
	
	/* Start identifying the ranges described in the selective_block_seq_ack starting from left to right. We will parse them	*/
	/* as 4 different 16-bit integers first and then we will identify the contents described in each 16-bit integer.			*/
	
	/* Identify the first block sequence map in the leftmost location.				*/
	temp_var = (temp_var << 48);
	temp_var = temp_var & selective_block_seq_ack;
	temp_var = (temp_var >> 48);
	block_seq_map [0] = temp_var;
	
	/* Identify the second 16-bit block sequence map.								*/
	temp_var = 65535; /* All 1's for a 16-bit integer.	*/
	temp_var = (temp_var << 32);
	temp_var = temp_var & selective_block_seq_ack;
	temp_var = (temp_var >> 32);
	block_seq_map [1] = temp_var;
	
	/* Identify the third 16-bit block sequence map.								*/
	temp_var = 65535; /* All 1's for a 16-bit integer.	*/
	temp_var = (temp_var << 16);
	temp_var = temp_var & selective_block_seq_ack;
	temp_var = (temp_var >> 16);
	block_seq_map [2] = temp_var;

	/* Identify the last 16-bit block sequence map.									*/
	temp_var = 65535; /* All 1's for a 16-bit integer.	*/
	temp_var = temp_var & selective_block_seq_ack;
	block_seq_map [3] = temp_var;
	
	for (i = 0; i < 9; i++)
		last_acked_bsn [i] = -1;
	
	last_acked_bsn [0] = arq_tx_ptr->wnd_start - 1;
	
	/* After bitmaps are extracted, create contiguous ranges of NACKs and ACKs. Note that we can have up to 8 ranges.	*/
	for (i = 0; i < 4; i++)
		{
		int						range1_ack_identifier = 1;
		int						range2_ack_identifier = 1;
		int						range_length;

		/* There are 2 ranges described in each block sequence MAP. Start extracting those ranges.					*/
		range1_ack_identifier = (range1_ack_identifier << 14) & (block_seq_map [i]);
		
		/* Read the length and update the last acked BSN value.		*/
		range_length = 63;
		range_length = (range_length << 7);
		range_length = range_length & (block_seq_map [i]);
		range_length = (range_length >> 7);

		if (((range1_ack_identifier == 0) && (last_range_is_nack)) ||
			((range1_ack_identifier != 0) && (!last_range_is_nack)))
			{
			int			temp_bsn;
			
			temp_bsn = last_acked_bsn [contiguous_ranges];
			
			/* Continuation of last range.				*/
			wimax_arq_bsn_increment (&temp_bsn, range_length);
			(last_acked_bsn [contiguous_ranges]) = temp_bsn;
			}
		else
			{
			int			temp_bsn; 
			
			contiguous_ranges += 1;
			temp_bsn = (last_acked_bsn [contiguous_ranges - 1]);
			
			/* New range has begun.						*/
			wimax_arq_bsn_increment (&temp_bsn, range_length);
			(last_acked_bsn [contiguous_ranges]) = temp_bsn;
			}
		
		if (range1_ack_identifier == 0)
			last_range_is_nack = OPC_TRUE;
		else
			last_range_is_nack = OPC_FALSE;	
		
		/* Get the second range identifier.								*/
		range2_ack_identifier = (range2_ack_identifier << 13) & (block_seq_map [i]);
		
		range_length = 63;
		range_length = (range_length << 1);
		range_length = range_length & (block_seq_map [i]);
		range_length = (range_length >> 1);
		
		if (((range2_ack_identifier == 0) && (last_range_is_nack)) ||
			((range2_ack_identifier != 0) && (!last_range_is_nack)))
			{
			int			temp_bsn;
			
			temp_bsn = (last_acked_bsn [contiguous_ranges]);
			
			/* Continuation of last range.				*/
			wimax_arq_bsn_increment (&temp_bsn, range_length);
			(last_acked_bsn [contiguous_ranges]) = temp_bsn;
			}
		else
			{
			int			temp_bsn; 
			
			contiguous_ranges += 1;
			temp_bsn = (last_acked_bsn [contiguous_ranges - 1]);
			
			/* New range has begun.						*/
			wimax_arq_bsn_increment (&temp_bsn, range_length);
			(last_acked_bsn [contiguous_ranges]) = temp_bsn;
			}
					
		if (range2_ack_identifier == 0)
			last_range_is_nack = OPC_TRUE;
		else
			last_range_is_nack = OPC_FALSE;
		}

	/* Once all block sequence MAPs are extracted, make an inventory of BSN values that are being acknowledged.	*/
	/* First store the reference point, which is the window start of the transmitter. wnd_start - 1 was the		*/
	/* last cumulative acknowledgement, so bitmap ranges should be interpreted from that point onwards.			*/
	
	for (i = 0; i < contiguous_ranges; i++)
		{
		int						index, listpos, list_size, range_length;
		WimaxT_Arq_Retx_Pdu*	retx_pdu_ptr;
		int						initial_bsn_to_look;
		

		/* Only odd numbered contiguous ranges show that the range is acknowledged.								*/
		if (fmod ((double) i, 2.0) != 0)
			{
			Boolean		more_pdus = OPC_TRUE;
			int			remaining_length;
			
			initial_bsn_to_look = last_acked_bsn [i];
			wimax_arq_bsn_increment (&initial_bsn_to_look, 1);
			
			/* Cache tha range length.						*/
			if (last_acked_bsn [i + 1] > last_acked_bsn [i])
				range_length = last_acked_bsn [i + 1] - last_acked_bsn [i];
			else
				range_length = ARQ_BSN_MODULUS - last_acked_bsn [i] + last_acked_bsn [i + 1];
			
			/* At this point, we have received acks for BSNs: (last_acked_bsn+1, last_acked_bsn+1+range_length mod ARQ_MAX)	*/
			/* Find the appropriate retransmitted PDUs noting 2 key facts: 													*/
			/* Fact 1: Retransmitted PDU count may be smaller. In this case, we will find multiple retransmitted PDUs		*/
			/* until we span the count described by the above range.														*/
			/* Fact 2: Retransmitted count may be larger. But it is only an artifact of either rest of the range being described	*/
			/* in forthcoming block sequence ack or there not being sufficient space to describe it here. In either case,			*/
			/* as long as we have found the beginning of the range, the retransmitted PDU can be safely destroyed.					*/
			
			/* First find the retransmission list size.																				*/
			list_size = op_prg_list_size (arq_tx_ptr->retx_buffer_lptr);
			
			index = 0;
			listpos = 0;
			remaining_length = range_length;
						
			while ((index < list_size) && (more_pdus))
				{
				retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_access (arq_tx_ptr->retx_buffer_lptr, listpos);
				
				/* Find the initial BSN.															*/
				if (retx_pdu_ptr->intital_bsn == initial_bsn_to_look)
					{
					retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_remove (arq_tx_ptr->retx_buffer_lptr, listpos);
									
					/* adjust the last acked_bsn.				*/
					wimax_arq_bsn_increment (&(last_acked_bsn [i]), retx_pdu_ptr->bsn_count);
					
					/* Adjust remaining_length.					*/
					remaining_length -= retx_pdu_ptr->bsn_count;
					
					/* Figure if we need to get out of this while loop if the BSN count has exceeded the indicated range.	*/
					if (remaining_length <= 0)
						more_pdus = OPC_FALSE;
					else
						wimax_arq_bsn_increment (&initial_bsn_to_look, retx_pdu_ptr->bsn_count);
					
					//if (op_prg_odb_ltrace_active ("block_seq_test"))
					//	printf ("\nRetransmitted element found: (start: %d, count: %d) remaining %d, time %lf", 
					//		retx_pdu_ptr->intital_bsn, retx_pdu_ptr->bsn_count, remaining_length, op_sim_time ());
						
					/* Destroy the retransmission queue element. All	*/
					/* memory and timers associated with it will be		*/
					/* destroyed/canceled.								*/
					wimax_arq_retx_pdu_destroy (&retx_pdu_ptr);
					}
				else
					{
					int			temp_var1 = last_acked_bsn [i];
					
					wimax_arq_bsn_increment (&temp_var1, range_length);
					
					if ((wimax_arq_bsn_greather_than (retx_pdu_ptr->intital_bsn, initial_bsn_to_look)) && 
						(wimax_arq_bsn_greather_than (retx_pdu_ptr->intital_bsn, temp_var1)))
						{
						/* Find out if we are already out of range without finding the required BSN...this can happen if this ACK has been sent more than once. 	*/
						more_pdus = OPC_FALSE;
						}
					
					else if (wimax_arq_bsn_greather_than (retx_pdu_ptr->intital_bsn, initial_bsn_to_look))
						{
						/* After the initial estimate is revised, also revise how much length is remaining.		*/
						wimax_arq_bsn_increment (&remaining_length, initial_bsn_to_look);
						wimax_arq_bsn_increment (&remaining_length, -(retx_pdu_ptr->intital_bsn));
						
						initial_bsn_to_look = retx_pdu_ptr->intital_bsn;
						
						/* adjust the last acked_bsn.				*/
						wimax_arq_bsn_increment (&(last_acked_bsn [i]), retx_pdu_ptr->bsn_count);
						
						/* If at this point, remaining_length = 0, we are done. Do not process the retransmission PDU.	*/
						if (remaining_length <= 0)
							break;
	
						retx_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_remove (arq_tx_ptr->retx_buffer_lptr, listpos);
						
						/* Adjust remaining_length.					*/
						remaining_length -= retx_pdu_ptr->bsn_count;
															
						/* Figure if we need to get out of this while loop if the BSN count has exceeded the indicated range.	*/
						if (remaining_length <= 0)
							more_pdus = OPC_FALSE;
						else
							wimax_arq_bsn_increment (&initial_bsn_to_look, retx_pdu_ptr->bsn_count);
					
						//if (op_prg_odb_ltrace_active ("block_seq_test"))
						//	printf ("\nRetransmitted element found: (start: %d, count: %d), current bsn to look %d, time %lf", 
						//		retx_pdu_ptr->intital_bsn, retx_pdu_ptr->bsn_count, initial_bsn_to_look, op_sim_time ());
						
						/* Destroy the retransmission queue element. All	*/
						/* memory and timers associated with it will be		*/
						/* destroyed/canceled.								*/
						wimax_arq_retx_pdu_destroy (&retx_pdu_ptr);
						}
					else if (wimax_arq_bsn_greather_than (initial_bsn_to_look, retx_pdu_ptr->intital_bsn))
						{
						/* Move to the next position and increase the last_acked_bsn by simply the PDU count.		*/
						listpos++;
						}
					}
				
				/* Move to the next index.															*/
				index += 1;
				}	
			}
		}

	//if (op_prg_odb_ltrace_active ("block_seq_test"))
	//	printf ("\n\n");
	
	FOUT;
	}

static Packet*
wimax_arq_data_q_fragment_packing_processing (int grant_size_bits, WimaxT_Shaper_Queue_Elem* sq_elem_ptr,  WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr;
	WimaxT_Mac_Header_Fields*	mac_header_field_ptr;
	WimaxT_Conn_Queue*			q_ptr;
	Packet*						mac_pdu_pkptr;
	Packet*						pdu_payload_pkptr;
	Packet*						sdu_pkptr;
	Packet*						next_sdu_pkptr;
	double						next_sdu_size;
	double						insert_time;	
	int							sdu_count;
	int							available_granted_blocks;
	int							available_granted_size_bytes;
	int							mac_overhead;
	int							blocks_to_send = 0;
	int							size_to_send_bytes = 0;
	int							wnd_free_blocks;
	int							available_granted_blocks_for_packing;
	int							wnd_limit;	
	double						seg_buf_remainder_size_bytes = 0;	
	WimaxT_Arq_Sdu_Number		sdu_count_start, sdu_count_end;
	int							rounded_block_count;
	int							unused_grant_size_bytes;
	int							piggyback_bwr_size = WIMAXC_INVALID_VALUE;

	/** This function builds a PDU extracting SDU blocks 	**/
	/** from the DATA Q. The MAC PDU payload and subheaders **/
	/** are determined by the size of the grant and the SDUs**/
	/** in the DATA Q.										**/
	/** Fragmentation and packing are perfomed as needed 	**/
	/** based on the grant size.							**/
	FIN (wimax_arq_data_q_fragment_packing_processing ());

	/* Access the data Q.									*/
	q_ptr = sq_elem_ptr->queue_ptr;
	
	/* Check if there are packets in the data queue or the 	*/
	/* segmentation buffer.									*/
	if ((sdu_count = (int) oms_buffer_num_elements_get (q_ptr->buffer)) <= 0 && 
		 wimax_sup_seg_buffer_size_get (q_ptr->seg_buffer_ptr) <= 0)
				FRET (OPC_NIL);
	
	/* Access the ARQ TX module.							*/
	arq_tx_ptr = wimax_sup_arq_tx_module_data_get_from_sq(sq_elem_ptr);

	/* Compute the current window limit (corresponding BSN).*/
	wnd_limit = (arq_tx_ptr->wnd_start + arq_tx_ptr->arq_params_ptr->wnd_size - 1) % ARQ_BSN_MODULUS;

	/* Make sure the next BSN is smaller than the window 	*/
	/* limit.												*/
	if (wimax_arq_bsn_greather_than (arq_tx_ptr->next_bsn_bwg, wnd_limit))
		{
		/* The next BSN already reached the window limit.	*/
		/* No grants can be used until there are available	*/
		/* blocks in the window.							*/
		FRET (OPC_NIL);		
		}		

	/* The BSN indicated by the next BSN is more recent		*/
	/* than the window limit (previous check). To 			*/
	/* compute the number of free blocks evaluate the 		*/
	/* actual numbers.										*/
	if (arq_tx_ptr->next_bsn_bwg > wnd_limit)
		{
		/* This means that the window is wraping around		*/
		/* the MAX BSN number allowed.						*/
		
		/* Get the difference between the BSNs.				*/
		wnd_free_blocks = (ARQ_BSN_MODULUS - arq_tx_ptr->next_bsn_bwg) + wnd_limit + 1;
		}
	else
		{
		/* Compute the number of free blocks within the ARQ TX	*/
		/* window.												*/
		wnd_free_blocks	= wnd_limit + 1 - arq_tx_ptr->next_bsn_bwg;
		}

	/* Check if the grant is enough for at least one 		*/
	/* ARQ block + MAC header + CRC32.						*/
	if ((grant_size_bits / 8) < (MAC_HEADER_SIZE_BYTES + WIMAXC_MAC_CRC32_OVERHEAD_BYTES + arq_tx_ptr->arq_params_ptr->block_size))
		FRET (OPC_NIL);

	/* Check if there is a PDU in the segmentation buffer	*/
	/* (remains of the previously processed/sent SDU).		*/	
	if (wimax_sup_seg_buffer_size_get (q_ptr->seg_buffer_ptr) == 0)
		{
		/* Segmentation buffer is empty.					*/	
		
		sdu_count--;
		
		/* Update the next SDU information.					*/
		wimax_arq_next_sdu_info_init_by_index (&(arq_tx_ptr->next_sdu_bwg_info), 0 /* pos 0 */, sq_elem_ptr);
		
		/* Dequeue the next SDU from the data Q.			*/	
		sdu_pkptr = (Packet *) oms_buffer_dequeue (q_ptr->buffer, OmsC_Buffer_Position_Head, op_sim_time ());

		/* Apply in sequence SDU delivery processing at the	*/
		/* ARQ TX module. The SDU will be associated with 	*/
		/* the current SDU count in the ARQ TX module. Then	*/
		/* the SDU count will be increased by one.			*/
		wimax_arq_tx_in_sequence_sdu_process (arq_tx_ptr, sdu_pkptr, &sdu_count_start);
		
		/* Insert the SDU about the be serviced in the 		*/
		/* segmentation buffer.								*/
		wimax_sup_seg_buffer_insert (q_ptr->seg_buffer_ptr, sdu_pkptr);
		}
	else
		{
		/* If the next PDU starts with the remainders of	*/
		/* a fragmented SDU retrieve the last SDU sequence	*/
		/* number sent that (which actually corresponds to	*/
		/* the pending fragment).							*/
		sdu_count_start = q_ptr->last_pdu_seq_number_sent;	
		}
	
	/* Initialy consider only one SDU sequence number will 	*/
	/* be included in the MAC PDU. This will increase if 	*/
	/* packing is performed in the PDU.						*/
	sdu_count_end = sdu_count_start;				
	
	/* Compute the number of blocks that can fit into		*/
	/* the grant size. First consider two packing subheaders*/
	/* to see if packing can actually happen.				*/	
	available_granted_blocks = (int) floor (((double) (grant_size_bits / 8) - 
		((double) MAC_HEADER_SIZE_BYTES + (double) WIMAXC_MAC_CRC32_OVERHEAD_BYTES + (2.0 * (WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES)))) / 
		(double) arq_tx_ptr->arq_params_ptr->block_size);
	
	/* Check if the available granted size are more than	*/
	/* the available window blocks.							*/
	if (available_granted_blocks > wnd_free_blocks)
		{	
		/* Grant goes over the window size, but we can 		 */
		/* only send up to the window size. So align   		 */
		/* appropriately                               		 */
		available_granted_blocks = wnd_free_blocks;

		/* Reduce the total grant in bits to the equivalent	*/
		/* in ARQ blocks.									*/
		grant_size_bits	= available_granted_blocks * (arq_tx_ptr->arq_params_ptr->block_size /*bytes*/ * 8 /*convert to bits*/);
		}
	
	/* Account for the generic MAC header overhead. 		*/
	/* Compute the portion of the grant that is initially 	*/
	/* available for SDUs.									*/
	available_granted_size_bytes = (grant_size_bits / 8) - (MAC_HEADER_SIZE_BYTES + WIMAXC_MAC_CRC32_OVERHEAD_BYTES);
		
	/* Align the grant size in  bits to be a multiple of 	*/
	/* bytes.												*/
	grant_size_bits = (int)floor ((double)(grant_size_bits / 8)) * 8;	
		
	/* Initially the MAC overhead is only the generic MAC	*/
	/* header.												*/
	mac_overhead = MAC_HEADER_SIZE_BYTES + WIMAXC_MAC_CRC32_OVERHEAD_BYTES;
	
	if ((piggyback_bwr_size = wimax_support_piggyback_bwr_evaluate (data_plane_config_ptr, sq_elem_ptr, OPC_NIL /* phy_profile_ptr*/, grant_size_bits, WIMAXC_INVALID_VALUE /*grant_size_symbols*/)) >= 0)
		{
		available_granted_size_bytes -= WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BYTES;		
		mac_overhead += WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BYTES;
		}
	
#ifndef OPD_NO_DEBUG
	/* DEBUG trace.											*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_grant"))
		{
		char	msg1[256];
		char	msg2[256];		

		wimax_arq_tx_module_info_print (arq_tx_ptr);

		sprintf (msg1, "Grant[%d], WND FREE blocks [%d] Q_sdu_count[%d].", (grant_size_bits / 8), wnd_free_blocks, sdu_count);
		sprintf (msg2, "PKT Size: bytes[%f] blocks[%d] -- PKT REM Size: bytes[%f] blocks[%d]", 
			arq_tx_ptr->next_sdu_bwg_info.total_size, arq_tx_ptr->next_sdu_bwg_info.total_blocks,
			arq_tx_ptr->next_sdu_bwg_info.rem_size, arq_tx_ptr->next_sdu_bwg_info.rem_blocks);
		
		op_prg_odb_print_minor (msg1, msg2, OPC_NIL);
		}
#endif	

	/* Access the next SDU from the data queue.		*/
	if ((next_sdu_pkptr = (Packet *) oms_buffer_access (q_ptr->buffer, OmsC_Buffer_Position_Head, &insert_time)) != OPC_NIL)
		next_sdu_size = (double) op_pk_total_size_get (next_sdu_pkptr) / 8.0;
	
	/* Check if packing is going to be possible. If this	*/
	/* is the case loop through the SDUs to perform packing.*/
	if ((sdu_count > 0) && 
		((available_granted_blocks > arq_tx_ptr->next_sdu_bwg_info.rem_blocks) ||
		(((available_granted_size_bytes - (2.0 * (WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES))) 
			 > (int) (arq_tx_ptr->next_sdu_bwg_info.rem_size)) &&
		 ((available_granted_size_bytes - (int) (arq_tx_ptr->next_sdu_bwg_info.rem_size) - (2.0 * (WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES))) 
			 > (int) (next_sdu_size)))))
		{
		do	{
			/* Accumulate the total number of blocks that	*/
			/* will be sent with the PDU.					*/
			blocks_to_send 		+= arq_tx_ptr->next_sdu_bwg_info.rem_blocks;

			/* Accumulate the size of the PDU.				*/	
			size_to_send_bytes	+= (int) arq_tx_ptr->next_sdu_bwg_info.rem_size;
			
			/* Accumulate the MAC overhead.					*/
			mac_overhead		+= WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES;
			
			/* Compute the remaining blocks.				*/
			wnd_free_blocks -= arq_tx_ptr->next_sdu_bwg_info.rem_blocks;
			
			/* Compute the remaining granted size.			*/
			available_granted_size_bytes -= ((int) arq_tx_ptr->next_sdu_bwg_info.rem_size + WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES);

			/*Stop if there are no more SDUs in the data Q.	*/	
			if (oms_buffer_num_elements_get (q_ptr->buffer) == 0)
				break;

			/* Access the next SDU from the data queue.		*/
			if ((next_sdu_pkptr = (Packet *) oms_buffer_access (q_ptr->buffer, OmsC_Buffer_Position_Head, &insert_time)) != OPC_NIL)
				next_sdu_size = (double) op_pk_total_size_get (next_sdu_pkptr) / 8.0;
			
			/*Stop if there are no more SDUs in the data Q.	*/	
			if (next_sdu_size > available_granted_size_bytes &&
				arq_tx_ptr->arq_params_ptr->block_size > available_granted_size_bytes)
				break;
			
			/* Update the next SDU information.				*/
			wimax_arq_next_sdu_info_init_by_index (&(arq_tx_ptr->next_sdu_bwg_info), 0 /* pos 0 */, sq_elem_ptr);
			
			/* Remove the next SDU from the data queue.		*/
			sdu_pkptr = (Packet *) oms_buffer_dequeue (q_ptr->buffer, OmsC_Buffer_Position_Head, op_sim_time ());
			
			/* Apply in sequence SDU delivery processing at the	*/
			/* ARQ TX module. The SDU will be associated with 	*/
			/* the current SDU count in the ARQ TX module. Then	*/
			/* the SDU count will be increased by one.			*/
			wimax_arq_tx_in_sequence_sdu_process (arq_tx_ptr, sdu_pkptr, &sdu_count_end);
			
			
			/* Update the DATA Q statistics.			*/
			wimax_mac_support_dequeue_stat_update (sq_elem_ptr, sdu_pkptr);
			
			/* If a window pointer has been set for 		*/
			/* controlling the BWRs, update the position 	*/
			/* of the current SDU.							*/
			if (arq_tx_ptr->next_sdu_bwr_info.q_position != WimaxT_Sdu_Pos_Invalid)
				{
				if (arq_tx_ptr->next_sdu_bwr_info.q_position == 0)
					arq_tx_ptr->next_sdu_bwr_info.q_position = WimaxT_Sdu_Pos_Invalid;
				else 
					arq_tx_ptr->next_sdu_bwr_info.q_position -= 1;
				}
				
			/* Insert it into the segmentation buffer for	*/
			/* fragmentation and packing.					*/
			wimax_sup_seg_buffer_insert (q_ptr->seg_buffer_ptr, sdu_pkptr);

			/* Recompute the number of available blocks		*/
			/* to see if another SDU can be packed.			*/
			available_granted_blocks_for_packing = (int) floor (((double) available_granted_size_bytes - 
												(2.0 * (WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES))) / 
												(double) arq_tx_ptr->arq_params_ptr->block_size);

#ifndef OPD_NO_DEBUG
			/* DEBUG trace.									*/			
			if (op_prg_odb_ltrace_active ("wimax_arq_grant"))
				{
				char	msg1[256];
				char	msg2[256];		
		
				sprintf (msg1, "Avail Grant[%d], WND FREE blocks [%d].", available_granted_size_bytes, wnd_free_blocks);
				sprintf (msg2, "PKT Size: bytes[%f] blocks[%d] -- PKT REM Size: bytes[%f] blocks[%d]", 
					arq_tx_ptr->next_sdu_bwg_info.total_size, arq_tx_ptr->next_sdu_bwg_info.total_blocks,
					arq_tx_ptr->next_sdu_bwg_info.rem_size, arq_tx_ptr->next_sdu_bwg_info.rem_blocks);
				
				op_prg_odb_print_minor (msg1, msg2, OPC_NIL);
				}
#endif			
			}
		while 	(available_granted_blocks_for_packing < wnd_free_blocks && 
				(size_to_send_bytes + mac_overhead + 
				 WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES + (int)(arq_tx_ptr->next_sdu_bwg_info.rem_size))
				 < (grant_size_bits / 8));
		
		/* Recompute the number of available blocks to see	*/
		/* if a fragment of the last SDU can be packed.		*/
		/* Notice that at this point only one subheader is	*/
		/* accounted for.									*/
		available_granted_blocks = (int) floor (((double)available_granted_size_bytes - 
											(WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES)) / 
												(double) arq_tx_ptr->arq_params_ptr->block_size);
		
		/* Check if there are available granted blocks.		*/
		if (available_granted_blocks > 0)
			{
			/* If at least one more ARQ block can fit into	*/
			/* the grant, then fragmentation will ocurr with*/
			/* this last SDU. Altough since packing has been*/
			/* performed, a packing subheader will be used 	*/
			/* in this case.								*/

			/* Account for the subheader of the last SDU (of 	*/
			/* fragment of SDU).								*/
			mac_overhead += WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES;
			available_granted_size_bytes -= WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES;
			}
		}
	else
		{
		/* No need for packing. Process only the next SDU	*/
		/* or SDU remainder.								*/

		/* As per the standard, for ARQ connections a   	*/
		/* fragmentation subheader must be included even	*/
		/* if an unfragmented SDU is inserted alone into	*/
		/* an MPDU                                      	*/
		available_granted_size_bytes -= WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES;
		
		/* Convert to ARQ blocks.						*/
		available_granted_blocks = (int) floor ((double)available_granted_size_bytes / (double )arq_tx_ptr->arq_params_ptr->block_size);

		/* Increase the size of the MAC overhead.		*/	
		mac_overhead += WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES;
		
		/* Check if the available granted size is enought to*/
		/* serve the remaining part of the SDU.				*/
		if ((available_granted_blocks <= wnd_free_blocks) && 
			(available_granted_size_bytes >=  arq_tx_ptr->next_sdu_bwg_info.rem_size))
			{
			/* The grant has enough space for the remaining */
			/* size of the SDU.	Match the available 		*/
			/* granted blocks to the remainder blocks in the*/
			/* SDU. So, this SDU is processed without 		*/
			/* fragmentation.								*/
			available_granted_blocks = arq_tx_ptr->next_sdu_bwg_info.rem_blocks;
			}
		else if (available_granted_blocks > wnd_free_blocks)
			{
			/* Grant goes over the window size, but we can  */
			/* only send up to the window size. So align    */
			/* appropriately                                */
			available_granted_blocks = wnd_free_blocks;
			}
		}
	
	/* Check if there are enough granted blocks to serve the*/
	/* remaining blocks in the last SDU.					*/
	if (available_granted_blocks >= arq_tx_ptr->next_sdu_bwg_info.rem_blocks)
		{
		/* The last SDU is going unfragmented. Consider its	*/
		/* entire size.										*/
		
		/* Increase the total count of bytes about to be 	*/
		/* sent (by the number of remaining bytes in the SDU).*/
		size_to_send_bytes += (int) arq_tx_ptr->next_sdu_bwg_info.rem_size;
		
		/* Increase the number of blocks to about be sent 	*/
		/* (by the number of block within the SDU).			*/
		blocks_to_send 	+= arq_tx_ptr->next_sdu_bwg_info.rem_blocks;
		
		/* Make sure that next SDU info contains the data	*/
		/* of the next SDU in the data Q.					*/
		wimax_arq_next_sdu_info_init_by_index (&arq_tx_ptr->next_sdu_bwg_info, 0 /* pos 0 */, sq_elem_ptr);
		
		/* There are zero bytes remaining in the 			*/
		/* segmentation buffer.								*/		
		seg_buf_remainder_size_bytes = 0.0;
		}
	else if (available_granted_blocks > 0) /* There is at least one block left	*/
		{
		/* The last SDU is fragmented. Consider only the	*/
		/* available space within the grant.				*/

		/* Increase the total count of bytes about to be 	*/
		/* sent.											*/
		size_to_send_bytes 	+= (available_granted_blocks * arq_tx_ptr->arq_params_ptr->block_size);
		
		/* Increase the number of blocks to about be sent.	*/
		blocks_to_send 		+= available_granted_blocks;
	
		/* Update the information about this last SDU.		*/
		arq_tx_ptr->next_sdu_bwg_info.rem_size -= (available_granted_blocks * arq_tx_ptr->arq_params_ptr->block_size);
		arq_tx_ptr->next_sdu_bwg_info.rem_blocks = (int) ceil (arq_tx_ptr->next_sdu_bwg_info.rem_size / (double) arq_tx_ptr->arq_params_ptr->block_size); 		
		if (arq_tx_ptr->next_sdu_bwg_info.rem_size < 0)
			arq_tx_ptr->next_sdu_bwg_info.rem_size = 0;
					
		/* UPdate the remaining size in the segmentation 	*/
		/* buffer.											*/
		seg_buf_remainder_size_bytes = (double) arq_tx_ptr->next_sdu_bwg_info.rem_size;
		}

	/* At least one block should be sent. Otherwise skip the*/
	/* grant.												*/
	if (size_to_send_bytes <= 0)
		FRET (OPC_NIL);
	
	/* Remove all bits from the segmentation buffer, that 	*/
	/* can be served by this grant.							*/
	pdu_payload_pkptr = wimax_sup_seg_buffer_remove (q_ptr->seg_buffer_ptr, (size_to_send_bytes));
	
	/* Set the remainder size in the segmentation buffer.	*/
	q_ptr->seg_buffer_ptr->rem_size = (int) floor (seg_buf_remainder_size_bytes);

	/* If the grant is not fully used it produces burst		*/
	/* padding overhead (grant wastage due to aligning SDU	*/
	/* segments to ARQ blocks). Accumulate the grant		*/
	/* portions that are wasted to recover that BW if 		*/
	/* needed.												*/
	if ((size_to_send_bytes + mac_overhead) < (grant_size_bits / 8))
		{
		/* Compute the unused portion of the grant.			*/
		unused_grant_size_bytes = (grant_size_bits / 8) - (size_to_send_bytes + mac_overhead);
		
		/* Accumulate the unused grant size.				*/
		arq_tx_ptr->burst_padding_overhead_bytes += unused_grant_size_bytes;
			
		if (op_prg_odb_ltrace_active ("wimax_arq_grant_waste"))
			{
			char 	msg [256]; 
				
			sprintf (msg, "\tAccumulating unused grant. Grant size[%d] used[%d] unused [%d] total unused [%d]  rem seg[%d].", 
				(grant_size_bits / 8) , (size_to_send_bytes + mac_overhead),
				unused_grant_size_bytes, arq_tx_ptr->burst_padding_overhead_bytes, (int) floor (seg_buf_remainder_size_bytes)); 
			op_prg_odb_print_minor (msg, OPC_NIL); 
			}
		}
	
	/* Check if there is a SDU remainder in the segmentation*/
	/* buffer.												*/
	if ((int)floor (seg_buf_remainder_size_bytes) > 0)
		{
		/* Since a fragment of the last SDU will wait in	*/
		/* the segmentation buffer, store its corresponding */
		/* SDU sequence number in the queue information.	*/
		/* This SDU sequence will be the starting SDU 		*/
		/* sequence number in the next MAC PDU.				*/
		q_ptr->last_pdu_seq_number_sent = sdu_count_end;	
		
		/* If the grant wastage due to burst padding overhead*/
		/* is equal or larger than the waiting segment, 	*/
		/* generate a BW request to recover the wasted grant*/
		/* space.											*/
		/* Notice the request can be made for less than one	*/
		/* ARQ block (because the segment waiting may be	*/
		/* less than an ARQ block).							*/
		if (arq_tx_ptr->burst_padding_overhead_bytes >= ((int) floor(seg_buf_remainder_size_bytes)))
			{
			/* Add MAC header and fragmentation subheader overheads.			*/	
			arq_tx_ptr->burst_padding_overhead_bytes = arq_tx_ptr->burst_padding_overhead_bytes + WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES + MAC_HEADER_SIZE_BYTES;

			/* Create and insert a new BWR into the 		*/
			/* bandwidth request queue.						*/
			/* Using a piggy back BW request (if space for	*/
			/* the grant mgmt subheader is available) would */
			/* be more efficient. Update as needed.			*/
			wimax_support_bw_request_insert (sq_elem_ptr,(arq_tx_ptr->burst_padding_overhead_bytes * 8 /*convert to bits*/));
			
			if (op_prg_odb_ltrace_active ("wimax_arq_grant_waste"))
				{
				char 	msg [256]; 
				
				sprintf (msg, "\t\tSegment pending, requesting unused grant [%d].", 
					arq_tx_ptr->burst_padding_overhead_bytes); 
				op_prg_odb_print_minor (msg, OPC_NIL); 
				}
			
			/* Reset the overhead.							*/
			arq_tx_ptr->burst_padding_overhead_bytes = 0;
			}
		
		/* If anything remains in the buffer, it must be part */
		/* of only one packet (because we are placing whole   */
		/* packets in the segmentation buffer only as needed).*/
		/* In being segmented, it will introduce an unforeseen*/
		/* extra MAC header for the packet, for which no  	  */
		/* bandwidth request was issued. Cumulate this amount */
		/* into the tally bits for this connection.			  */
		/* Do this for non-UGS connections, for there cannot  */
		/* be any bandwidth requests for UGS.				  */
		if ((sq_elem_ptr->service_flow_ptr->params_ptr->scheduling_type != WimaxC_UGS) && 
			(sq_elem_ptr->service_flow_ptr->params_ptr->scheduling_type != WimaxC_ertPS))
			{
	
			q_ptr->seg_buffer_ptr->tally_bits += MAC_HEADER_SIZE_BITS; 
		
			/* Check if time to request more */
			if (q_ptr->seg_buffer_ptr->tally_bits >= sq_elem_ptr->service_flow_ptr->avg_sdu_size)
				{
				/* Create and insert a new BWR into the bandwidth request 	*/
				/* queue.														*/
				wimax_support_bw_request_insert (sq_elem_ptr, q_ptr->seg_buffer_ptr->tally_bits);
				
				if (WIMAX_TRACE_DATA || WIMAX_TRACE_TALLY)
					{
					char 	msg [256]; 
					
					sprintf (msg, "Generating ARQ tally bandwidth request for (%d bits). Resetting tally to 0.", 
						q_ptr->seg_buffer_ptr->tally_bits); 
					op_prg_odb_print_minor (msg, OPC_NIL); 
					}
				
				/* Reset tally bits */
				q_ptr->seg_buffer_ptr->tally_bits = 0; 
				}
			}
		}
	else
		{
		/* If there is not SDU segment in the segmentation	*/
		/* buffer it means that there the last SDU was 		*/
		/* allocated entirely (in this grant processing and */
		/* in previous ones). In this case since no 		*/
		/* segments are pending it is not imperative to 	*/
		/* request the grants wasted (due to burst padding 	*/
		/* overhead) if it is smaller than a block. A grant	*/
		/* smaller than a block may only be used by the last*/
		/* segment of an SDU.								*/
		/* Check if there is any grant wastage accumulated.	*/
		/* If the waste is at least one ARQ block in size, 	*/
		/* then request the wasted amount.					*/
		if (arq_tx_ptr->burst_padding_overhead_bytes >= arq_tx_ptr->arq_params_ptr->block_size)
			{
			/* First round the BW request size to the next	*/
			/* multiple of ARQ blocks. At this point any 	*/
			/* fraction of the request smaller than a block	*/
			/* may not be used at all unless it is used by	*/
			/* the tail of an SDU (which is not guaranted, 	*/
			/* and at least now there is no such a segment	*/
			/* waiting in the segmentation buffer.			*/		
			
			/* Obtain the number of blocks.					*/
			rounded_block_count = (int) ceil ((double)arq_tx_ptr->burst_padding_overhead_bytes / (double)arq_tx_ptr->arq_params_ptr->block_size);
			
			/* Round the overhead size to the next multiple	*/
			/* of ARQ blocks. Add MAC header and 			*/
			/* fragmentation subheader overheads.			*/	
			arq_tx_ptr->burst_padding_overhead_bytes = (rounded_block_count * arq_tx_ptr->arq_params_ptr->block_size) 
													+ WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES + MAC_HEADER_SIZE_BYTES;
			
			/* Create and insert a new BWR into the 		*/
			/* bandwidth request queue.						*/
			/* Using a piggy back BW request (if space for	*/
			/* the grant mgmt subheader is available) would */
			/* be more efficient. Update as needed.			*/
			wimax_support_bw_request_insert (sq_elem_ptr,(arq_tx_ptr->burst_padding_overhead_bytes * 8 /*convert to bits*/));

			if (op_prg_odb_ltrace_active ("wimax_arq_grant_waste"))
					{
					char 	msg [256]; 
					
					sprintf (msg, "\t\tRequesting unused grant [%d].", 
						arq_tx_ptr->burst_padding_overhead_bytes); 
					op_prg_odb_print_minor (msg, OPC_NIL); 
					}
			
			/* Reset the overhead.							*/
			arq_tx_ptr->burst_padding_overhead_bytes = 0;
			}
		}

	/* Create MAC PDU */
	mac_pdu_pkptr = wimax_support_generic_mac_pdu_create (sq_elem_ptr->service_flow_ptr->cid);		

	/* Encapsulate the payload SDU */
	op_pk_nfd_set_pkt (mac_pdu_pkptr, "MAC SDU", pdu_payload_pkptr); 		

	/* Assign the values to the corresponding fields in		*/
	/* the 	corresponding MAC header fields.				*/	
	
	/* Set the BSN information in the MAC PDU.				*/
	/* Allocate pool memory for the PDU element.			*/
	op_pk_nfd_access (mac_pdu_pkptr, "MAC Header", &mac_header_field_ptr);
	mac_header_field_ptr->bsn_start = arq_tx_ptr->next_bsn_bwg;
	mac_header_field_ptr->bsn_count = blocks_to_send;
	mac_header_field_ptr->sdu_start = sdu_count_start;
	mac_header_field_ptr->sdu_end = sdu_count_end;
	
	/* Resize the mac pdu to account for subheaders also.	*/
	/* The generic MAC header size is already accounted in 	*/
	/* the wimax_mac_pdu packet format.						*/
	/* Note that CRC32 overhead was previously added into	*/
	/* mac_overhead.										*/

	op_pk_bulk_size_set (mac_pdu_pkptr, (OpT_Packet_Size)((mac_overhead - MAC_HEADER_SIZE_BYTES) * 8));
	
	/* A piggyback BW request was computed earlier, then 	*/
	/* add it to the MAC PDU.								*/
	if (piggyback_bwr_size >= 0)
		wimax_support_grant_mgmt_suheader_piggyback_bwr_set (mac_pdu_pkptr, piggyback_bwr_size);			
	
#ifndef OPD_NO_DEBUG	
	/* DEBUG trace.											*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_seq"))
		{
		char	msg1[256];
		
		sprintf ( msg1, "ARQ TX: Sending PDU -->  BSN[%d] BSN_count[%d] --> SDU_start[%d.%d]   SDU_end[%d.%d]",
			mac_header_field_ptr->bsn_start, mac_header_field_ptr->bsn_count, 
			mac_header_field_ptr->sdu_start.range_count, mac_header_field_ptr->sdu_start.count,
			mac_header_field_ptr->sdu_end.range_count, mac_header_field_ptr->sdu_end.count);
		
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}
#endif	

	/* Update the next BSN value. Increase it by the		*/
	/* total number of blocks of the just-created PDU.		*/
	wimax_arq_bsn_increment (&(arq_tx_ptr->next_bsn_bwg), blocks_to_send);

#ifndef OPD_NO_DEBUG	
	/* DEBUG trace.											*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_grant"))
		{
		char	msg1[256];
		
		sprintf ( msg1, "Size to send[%d], Blocks to send [%d], Buff Rem size [%f], Buff Rem Size[%d] , Piggyback BWR[%d]",
			size_to_send_bytes, blocks_to_send, seg_buf_remainder_size_bytes, wimax_sup_seg_buffer_size_get(q_ptr->seg_buffer_ptr), piggyback_bwr_size);
		
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}
	else if (op_prg_odb_ltrace_active ("wimax_buf"))
		{
		char	msg1[256];
		
		sprintf ( msg1, "Size to send[%d], Blocks to send [%d], Buff Rem size [%f], Buff size[%d], sar_buf_size[%f]",
			size_to_send_bytes, blocks_to_send, seg_buf_remainder_size_bytes, wimax_sup_seg_buffer_size_get(q_ptr->seg_buffer_ptr),
			(double)op_sar_buf_size (q_ptr->seg_buffer_ptr->buffer_sbhdl) );
		
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}	
#endif	
		
	FRET (mac_pdu_pkptr);
	}

static void 
wimax_sup_seg_buffer_insert (WimaxT_Seg_Buffer* seg_buf_ptr, Packet* sdu_pkptr)
	{
	/** Isert the SDUs into the segmentation buffer, 	**/
	/** keeping track of the size (in bytes) stored into**/
	/** the segmentation buffer.						**/
	FIN (wimax_sup_seg_buffer_insert ());

	/* Compute the SDU size in bytes.					*/
	seg_buf_ptr->rem_size += (int) op_pk_total_size_get (sdu_pkptr) / 8;
		
	/* Insert the SDU into the segmentation buffer.		*/	
	op_sar_segbuf_pk_insert (seg_buf_ptr->buffer_sbhdl, sdu_pkptr, 0);
	
	FOUT;
	}

static Packet* 
wimax_sup_seg_buffer_remove (WimaxT_Seg_Buffer* seg_buf_ptr, double size_bytes)
	{
	Packet*	pdu_pkptr;

	/** Removes fragments of data from the segmentation	**/
	/** buffer, keeping track of the size (in bytes) 	**/
	/** stored into the segmentation buffer.			**/
	FIN (wimax_sup_seg_buffer_remove ());
	
	/* Make sure that the size is greater               */
	/* than 0                                           */
	if (size_bytes <= 0)
		FRET (OPC_NIL);

	/* Substract the removed size.						*/
	seg_buf_ptr->rem_size -= (int) size_bytes;

	/* Remove the fragment out of the segmentation 		*/
	/* buffer.											*/
	pdu_pkptr = op_sar_srcbuf_seg_remove (seg_buf_ptr->buffer_sbhdl, (OpT_Sar_Size) (size_bytes * 8));

	FRET (pdu_pkptr);
	}

static void
wimax_sup_seg_buffer_flush (WimaxT_Seg_Buffer* seg_buf_ptr)
	{
	Packet*	pdu_pkptr;
	OpT_Sar_Size size_bits;

	/** Flushses the segmentation buffer **/
	FIN (wimax_sup_seg_buffer_flush ());
	
	size_bits = op_sar_buf_size (seg_buf_ptr->buffer_sbhdl);
	
	/* Make sure that the size of the buffer is greater */
	/* than 0                                           */
	if (size_bits <= 0)
		FOUT;

	/* Remove the fragment out of the segmentation 		*/
	/* buffer.											*/
	pdu_pkptr = op_sar_srcbuf_seg_remove (seg_buf_ptr->buffer_sbhdl, size_bits);
	
	op_pk_destroy (pdu_pkptr);

	FOUT;
	}

static Packet*
wimax_arq_retx_q_grant_processing (int grant_size_bits, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr;
	Packet*						copy_pdu_pkptr = OPC_NIL;
	WimaxT_Arq_Retx_Pdu*		pdu_ptr;		
	int							pdu_count;
	int							pdu_index;
	int							piggyback_bwr_size;
	int                         max_pdu_bits = 0;
	
	/** This function looks into the ARQ transmission queue for a	**/
	/** PDU that requires retranmission (PDU in 					**/
	/** wait_for_retranmission state). The first PDU waiting to be	**/
	/** retransmitted that fits the BWR passed to this function, 	**/
	/** will be retransmitted using the indicated frame allocation	**/
	/** (its packet pointer will be returned to the caller).		**/
	/** If there are no PDUs waiting for retransmission or none of	**/
	/** them can fit in the BWR, then the function returns OPC_NIL.	**/
	/** The function also checks for PDUs in discarded state, and 	**/
	/** destroy them.												**/
	FIN (wimax_arq_retx_q_grant_processing ());

	/* Access the ARQ TX module.									*/
	arq_tx_ptr = wimax_sup_arq_tx_module_data_get_from_sq(sq_elem_ptr);
	
	/* If the retransmission buffer is empty exit and return NIL.	*/
	if ((pdu_count = op_prg_list_size (arq_tx_ptr->retx_buffer_lptr)) == 0)
		FRET (OPC_NIL);
	
	/* Loop through the PDUs in the retransmission buffer looking  	*/
	/* for the first PDU that can fit into this grant.				*/
	for (pdu_index = 0 ; pdu_index < pdu_count ; pdu_index++)
		{
		/* Access the next PDU in the buffer.						*/
		pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_access (arq_tx_ptr->retx_buffer_lptr, pdu_index);
		
		/* Destroy this PDU is tagged as "discarded".				*/
		if (pdu_ptr->state == WimaxT_Block_State_Discarded)
			{
			pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_list_remove (arq_tx_ptr->retx_buffer_lptr, pdu_index);			
			
			/* Destroy the discarded PDU element.					*/
			wimax_arq_retx_pdu_destroy (&pdu_ptr);
			
			/* The PDU count and index just got reduced because of	*/
			/* the PDU that was destroyed/removed. Reduce the PDU	*/
			/* count and index.										*/ 
			pdu_index--;
			pdu_count--;
			
			/* Continue with the next iteration.					*/	
			continue;
			}

#ifndef OPD_NO_DEBUG
		/* DEBUG trace. 									*/
		if (op_prg_odb_ltrace_active ("wimax_arq_retx_buf"))
			{
			char msg1[256];
	
			sprintf (msg1, "PDU [%d %d], State[%d], PDU size[%f] bits, Grant size[%d] bits. arq window start: %d", 
				pdu_ptr->intital_bsn, pdu_ptr->bsn_count, pdu_ptr->state, pdu_ptr->pdu_size_bits, grant_size_bits, arq_tx_ptr->wnd_start);			
			op_prg_odb_print_major ("Evaluating PDU in ReTx Buffer:", msg1, OPC_NIL);
			}
#endif

		/* Check if the current PDU is waiting for retransmission	*/
		/* and it can fit into the grant.							*/
		if ((pdu_ptr->state == WimaxT_Block_State_Wait_For_Retx) &&
			(int) pdu_ptr->pdu_size_bits <= grant_size_bits)
			{
			/* This PDU will use the grant. Create a copy of the 	*/
			/* PDU packet for retransmission.						*/
			copy_pdu_pkptr =  op_pk_copy (pdu_ptr->pdu_pkptr);
			
			/* The copy of this PDU that stays in the retransmission*/
			/* queue is now outstanding.							*/
			pdu_ptr->state = WimaxT_Block_State_Oustanding;

			/* Update the traffic sent statistics.					*/
			wimax_arq_tx_retx_traffic_sent_stat_update (arq_tx_ptr, copy_pdu_pkptr);
			
			/* When compensating the grant, the following heuristic is used:		*/
			/* We will compensate the maximum of incoming grant and the maximum size of retransmission PDU recorded so far.	*/
			/* This ensures that retransmission PDUs do not keep waiting needlessly in case there is not enough grant.		*/
			/* It also avoids pathological cases where a large size retransmission PDU never receives enough grant.			*/
			grant_size_bits = (grant_size_bits > max_pdu_bits) ? grant_size_bits : max_pdu_bits;
			
			/* Verify that piggy back BW req is enabled on this		*/
			/* MS. Also ake sure that the MAC header overhead can 	*/
			/* fit the size of the grant.							*/
			if ((data_plane_config_ptr->piggy_back_bw_req_enabled == OPC_TRUE) &&
				(((int)pdu_ptr->pdu_size_bits + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BITS) <= grant_size_bits))
				{
				/* The grant can take the overhead of the Grant MGMT*/
				/* subheader, send a piggyback BW request equivalent*/
				/* to the grant taken for retransmission.			*/	
				piggyback_bwr_size = grant_size_bits + WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BITS + MAC_HEADER_SIZE_BITS + WIMAXC_MAC_CRC32_OVERHEAD_BITS + (arq_tx_ptr->arq_params_ptr->block_size * 8);


				if (op_prg_odb_ltrace_active ("wimax_pb_bwr"))
					{
					char msg[256];
				
					sprintf (msg, "Generating Piggy Back BW request for ARQ Retransmission. Size[%d]", piggyback_bwr_size);
				
					op_prg_odb_print_major ("Piggyback BW Request ", msg, OPC_NIL);
					}
				
				
				/* Set the Grant MGMT Subheader in the MAC PDU		*/
				/* indicating the size of the BW request.			*/	
				wimax_support_grant_mgmt_suheader_piggyback_bwr_set (copy_pdu_pkptr, piggyback_bwr_size);			
				}
			else
				{
				/* Compensate the BWR taken by the retransmission PDU.	*/
				wimax_support_bw_request_insert (arq_tx_ptr->tx_module_ptr, grant_size_bits + 
					WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BITS + MAC_HEADER_SIZE_BITS + WIMAXC_MAC_CRC32_OVERHEAD_BITS + (arq_tx_ptr->arq_params_ptr->block_size * 8));			
				}
			
			/* Return s copy of the PDU for retransmission.			*/
			FRET (copy_pdu_pkptr);
			}
		
		/* Record the maximum size of retransmitted PDU seen so far.		*/
		else if ((pdu_ptr->state == WimaxT_Block_State_Wait_For_Retx) && ((int) pdu_ptr->pdu_size_bits > max_pdu_bits))
			max_pdu_bits = (int) pdu_ptr->pdu_size_bits;
		}
	
	/* If the loop was completed without finding a PDU for the grant*/
	/* then notify this to the caller.								*/
	/* Also this means that the incoming grant was insufficient to accomodate any retransmission PDU. 	*/
	/* We have no guarantee that an upcoming grant would be able to accomodate at least 1 retransmission PDU.	*/
	/* In order to avoid a pathological case of retransmission PDUs getting stuck forever, insert a bandwidth	*/
	/* request proactively with max_pdu_bits. We may overprovision, but it's better than no-provision at all.	*/
	if (max_pdu_bits > 0)
		{
		wimax_support_bw_request_insert (arq_tx_ptr->tx_module_ptr, max_pdu_bits + 
				WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BITS + MAC_HEADER_SIZE_BITS + WIMAXC_MAC_CRC32_OVERHEAD_BITS + (arq_tx_ptr->arq_params_ptr->block_size * 8));
		}
		
	FRET (OPC_NIL);
	}

static void
wimax_arq_retx_pdu_destroy (WimaxT_Arq_Retx_Pdu** pdu_pptr)
	{
	
	/** Destroys a retransmission PDU element.		**/
	FIN (wimax_arq_retx_pdu_destroy ());
	
	/* Sanity check, the element cannot be NIL.		*/
	if (*pdu_pptr == OPC_NIL)
		FOUT;

	/* Destroy the packet (PDU).					*/
	op_pk_destroy ((*pdu_pptr)->pdu_pkptr);
	
	/* Destroy the retransmission/lifetime timer if	*/
	/* any.											*/
	op_ev_cancel_if_pending ((*pdu_pptr)->retry_lifetime_evhdl); 
		
	/* Free the memory used by the PDU element.		*/
	op_prg_mem_free (*pdu_pptr);
	
	FOUT;
	}
	
static WimaxT_Arq_Retx_Pdu*
wimax_arq_retx_pdu_copy_enqueue (Packet* pdu_ptr, WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	WimaxT_Arq_Retx_Pdu*	arq_pdu_ptr;
	
	/** This function is call every time a PDU is 		**/
	/** transmitted for the first time. A copy of the 	**/
	/** PDU is created here and stored in the 			**/
	/** retransmission queue. The retransmission queue	**/
	/** keeps all ion information needed about PDU for 	**/
	/** further processing (e.g. ARQ block state). All	**/
	/** information about the PDU is kept in a 			**/
	/** retransmission PDU element (WimaxT_Arq_Retx_Pdu)**/
	FIN (wimax_arq_retx_pdu_copy_enqueue ());
	
	/* Create a PDU element that stores a copy of the	*/
	/* original PDU for future retransmission. 			*/
	/* The PDU element keeps a copy of the packet and 	*/
	/* the stat of the PDU (e.g. state, timer, etc.).	*/
	arq_pdu_ptr = wimax_arq_retx_pdu_element_create (pdu_ptr, arq_tx_ptr);
	
	/* Enqueue the PDU state/element at the end of the	*/
	/* retransmission queue.							*/
	op_prg_list_insert (arq_tx_ptr->retx_buffer_lptr, arq_pdu_ptr, OPC_LISTPOS_TAIL);
		
	FRET (arq_pdu_ptr);
	}
		
static WimaxT_Arq_Retx_Pdu*
wimax_arq_retx_pdu_element_create (Packet* pdu_ptr, WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	WimaxT_Arq_Retx_Pdu*		arq_pdu_ptr;
	WimaxT_Mac_Header_Fields*	mac_header_field_ptr;	
	
	/** Creates a retransmission PDU element.		**/
	/** Notice that the discard timer is not set by	**/
	/** this function.								**/
	FIN (wimax_arq_retx_pdu_element_create ());
	
	/* Allocate pool memory for the PDU element.	*/
	arq_pdu_ptr = (WimaxT_Arq_Retx_Pdu *) op_prg_pmo_alloc (arq_retx_pdu_pmh);
	
	/* Assign initial values.						*/
	
	/* Store the PDU packet into the retx PDU 		*/
	/* element.										*/	
	arq_pdu_ptr->pdu_pkptr 					= op_pk_copy (pdu_ptr);
	
	/* Compute the end of the life of this PDU.		*/
	if (arq_tx_ptr->arq_params_ptr->block_lifetime_interval_sec > 0)
		arq_pdu_ptr->target_block_lifetime_end	= op_sim_time () + arq_tx_ptr->arq_params_ptr->block_lifetime_interval_sec;
	else
		arq_pdu_ptr->target_block_lifetime_end	= 0;
		
	/* Compute the number of retranmissions for 	*/
	/* this PDU.									*/
	if (arq_tx_ptr->arq_params_ptr->retry_time_interval_sec > 0)
		arq_pdu_ptr->retry_count				= (int) floor (arq_tx_ptr->arq_params_ptr->block_lifetime_interval_sec / arq_tx_ptr->arq_params_ptr->retry_time_interval_sec);
	else
		arq_pdu_ptr->retry_count = 0;
	
	/* Store its size in bits.						*/
	arq_pdu_ptr->pdu_size_bits				= op_pk_total_size_get (pdu_ptr);
	
	/* Compute its size in ARQ blocks.				*/
	arq_pdu_ptr->pdu_size_blocks			= (int) ceil ((double) (arq_pdu_ptr->pdu_size_bits / 8.0) / (double) arq_tx_ptr->arq_params_ptr->block_size);

	/* Initially the PDU state is outstanding.		*/
	arq_pdu_ptr->state						= WimaxT_Block_State_Oustanding;	
	
	/* Assign the next BSN to the first block in	*/
	/* this PDU.									*/
	op_pk_nfd_access (pdu_ptr, "MAC Header", &mac_header_field_ptr); 		
	arq_pdu_ptr->intital_bsn	= mac_header_field_ptr->bsn_start;
	arq_pdu_ptr->bsn_count		= mac_header_field_ptr->bsn_count;	
	
	/* Store a reference to the TX ARQ module that 	*/
	/* owns this retx PDU.							*/
	arq_pdu_ptr->arq_tx_ptr					= arq_tx_ptr;

	FRET (arq_pdu_ptr);
	}

static void
wimax_arq_pdu_retry_lifetime_timers_set (WimaxT_Arq_Retx_Pdu* pdu_ptr)
	{
	double current_time;
	/** This function starts the retransmission timer or the 		**/
	/** lifetime timer for the PDU indicated by the caller.			**/
	/** A retransmission timer is scheduled unless the maximum		**/
	/** number of retransmissions is reached, in that case the 		**/
	/** lifetime timer is set for the PDU.							**/
	FIN (wimax_arq_pdu_retry_lifetime_timers_set ());
	
	/* Check if the maxmimum number of retransmissions is reached.	*/
	if (pdu_ptr->retry_count > 0)
		{
		/* Reduce the retransmission counter.						*/
		(pdu_ptr->retry_count)--;
		
		/* Schedule the next retrasnmission timer for this PDU.		*/
		pdu_ptr->retry_lifetime_evhdl = op_intrpt_schedule_call 
			(op_sim_time () + pdu_ptr->arq_tx_ptr->arq_params_ptr->retry_time_interval_sec, 
			 WIMAXC_ARQ_BLOCK_RETRY_TIMER_EXPIRES, wimax_arq_pdu_retry_timer_process_call, pdu_ptr);
		}
	else if (pdu_ptr->arq_tx_ptr->arq_params_ptr->block_lifetime_interval_sec > 0.0)
		{
		/* ARQ_BLOCK_LIFETIME is greather than zero. 				*/
#ifndef OPD_NO_DEBUG		
		/* DEBUG trace.								*/		
		if (op_prg_odb_ltrace_active ("wimax_arq_disc"))
			{
			char	msg1[256];
		
			sprintf (msg1, "PDU's initial BSN[%d], CID[%d], Src[%s], Dest[%s], Time[%.12f]", 
				pdu_ptr->intital_bsn, pdu_ptr->arq_tx_ptr->service_flow_ptr->cid, 
				pdu_ptr->arq_tx_ptr->service_flow_ptr->src_node_name_ptr, 
				pdu_ptr->arq_tx_ptr->service_flow_ptr->dest_node_name_ptr,
				pdu_ptr->target_block_lifetime_end);

			op_prg_odb_print_major ("Setting LIFETIME timer.", msg1, OPC_NIL);
			}
#endif
		current_time = op_sim_time ();
		
		if (current_time > pdu_ptr->target_block_lifetime_end)
			pdu_ptr->target_block_lifetime_end = current_time;
		
		/* Maximum number of retransmissions has been reached.		*/
		/* Schedule a timer at the end of the lifetime of this PDU.	*/
		pdu_ptr->retry_lifetime_evhdl = op_intrpt_schedule_call 
			(pdu_ptr->target_block_lifetime_end, 
			 WIMAXC_ARQ_BLOCK_LIFETIME_TIMER_EXPIRES, wimax_arq_pdu_lifetime_timer_process_call, pdu_ptr);
		}
	else if (pdu_ptr->arq_tx_ptr->arq_params_ptr->block_lifetime_interval_sec == 0.0)
		{
		/* When the block lifetime is set to zero it means it is 	*/
		/* set to infinity, then this PDU is indefinetely 			*/
		/* retransmitted until it is acknowledged.					*/
		
		/* Schedule the next retrasnmission timer for this PDU.		*/
		pdu_ptr->retry_lifetime_evhdl = op_intrpt_schedule_call 
			(op_sim_time () + pdu_ptr->arq_tx_ptr->arq_params_ptr->retry_time_interval_sec, 
			 WIMAXC_ARQ_BLOCK_RETRY_TIMER_EXPIRES, wimax_arq_pdu_retry_timer_process_call, pdu_ptr);
		}
	else
		{
		/* If block_lifetime_interval_sec is negative it means that	*/
		/* a serious problem has occurred, most likely the model 	*/
		/* has been customized. block_lifetime_interval_sec adquires*/
		/* its value directly from the corresponding attribute		*/
		/* and such attribute is configured to not accept negative	*/ 
		/* values.													*/	
		wimax_support_error ("ARQ Block Lifetime Interval is negative.", "The corresponding attribute is configured to not accept negative values."," A negative value is not expected and it could be sign of a serious problem, most likely due to customization of the model.");
		}
	
	FOUT;
	}

static void
wimax_arq_pdu_retry_timer_process_call (void* pdu_vptr, int PRG_ARG_UNUSED (code))
	{
	WimaxT_Arq_Retx_Pdu* 	pdu_ptr = (WimaxT_Arq_Retx_Pdu *) pdu_vptr;
	
	/** This function is call when a retransmission timers 		**/
	/** expires for a given PDU (ARQ blocks). It sets new 		**/
	/** timers as needed. Also it checks for old PDUs,  		**/
	/** which BSNs are older than the current TX window 		**/
	/** start. In those cases the PDUs are marked as 			**/
	/** discarded.												**/
	FIN (wimax_arq_pdu_retry_timer_process_call ());

	/* If the last BSN within this PDU is older than the current*/
	/* ARQ window start, then do not retransmit and tag the PDU	*/
	/* as discarded instead.									*/
	if (wimax_arq_bsn_greather_than (pdu_ptr->arq_tx_ptr->wnd_start, pdu_ptr->intital_bsn))
		{
		/* The BSNs within this PDU were already ACKed. Change	*/
		/* the state of the PDU to discarded.					*/
		pdu_ptr->state = WimaxT_Block_State_Discarded;
		
		FOUT;
		}
		
	/* Set the retransmission or the lifetime timer.			*/
	wimax_arq_pdu_retry_lifetime_timers_set (pdu_ptr);

#ifndef OPD_NO_DEBUG
	/* DEBUG trace.								*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_retx"))
		{
		char	msg1[256];
		
		sprintf (msg1, "PDU: initial bsn[%d], bsn count[%d], size bits[%f]", 
			pdu_ptr->intital_bsn, pdu_ptr->bsn_count, pdu_ptr->pdu_size_bits);

		op_prg_odb_print_major ("PDU retransmission timer expired.", msg1, OPC_NIL);
		}
#endif	
	
	/* The ARQ state for this PDU is now "waiting-for-			*/
	/* -retransmission". Once a grant is assigned to this PDU 	*/
	/* its state will change to  "outstanding".					*/
	/* Or if its lifetime timer expires its state will change	*/ 
	/* to "discarded".											*/
	pdu_ptr->state = WimaxT_Block_State_Wait_For_Retx;

	if (wimax_bs_ho_ms_resource_retain_timer_active(pdu_ptr->arq_tx_ptr->tx_module_ptr->ss_info_ptr))
		FOUT;
	
	/* Generate BWR for this retransmission PDU.				*/
	/* Create and insert a new BWR into the bandwidth request 	*/
	/* queue.														*/
	wimax_support_bw_request_insert (pdu_ptr->arq_tx_ptr->tx_module_ptr, (int) pdu_ptr->pdu_size_bits + WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BITS);
	
	FOUT;
	}

static void	
wimax_arq_pdu_lifetime_timer_process_call (void* pdu_vptr, int PRG_ARG_UNUSED (code))
	{
	WimaxT_Arq_Retx_Pdu* 				pdu_ptr = (WimaxT_Arq_Retx_Pdu *) pdu_vptr;
	WimaxT_Mac_Header_Fields*			mac_header_fields_ptr;
		
	/** Process the expiration of the lifetime timer for a given	**/
	/** PDU. When the lifetime expires the PDU (ARQ blocks within 	**/
	/** the PDU) should be set to "discarded" state and the 		**/
	/** corresponding discard timer should be started. The discard	**/
	/** timer is used to trigger the transmission of a ARQ discard 	**/
	/** message. If the PDU	was already acknowledged by the ARQ RX 	**/
	/** module, then the discard timer is not scheduled.			**/
	FIN (wimax_arq_pdu_lifetime_timer_process_call ());

	/* The lifetime for this PDU has expired.						*/
	/* Change this PDU's state to "discarded". Eventually 			*/
	/* "discarded" PDUs will be destroyed.							*/
	pdu_ptr->state = WimaxT_Block_State_Discarded;

	/* If the last BSN within this PDU is older than the current	*/
	/* ARQ window start, then do not schedule the the discard		*/
	/* timer for this PDU.											*/
	if (wimax_arq_bsn_greather_than (pdu_ptr->arq_tx_ptr->wnd_start, pdu_ptr->intital_bsn)	)
		{
		/* Abandon the schedule of the discard timer.				*/
		FOUT;
		}
	
	/* Update the BSN to be carried by the next discard message.	*/
	pdu_ptr->arq_tx_ptr->bsn_to_discard = (pdu_ptr->intital_bsn + pdu_ptr->bsn_count - 1) % ARQ_BSN_MODULUS;
	
	/* Check if in sequence delivery is enabled on					*/
	/* this connection.												*/
	if (pdu_ptr->arq_tx_ptr->arq_params_ptr != OPC_NIL &&
		pdu_ptr->arq_tx_ptr->arq_params_ptr->in_sequence_delivery_enabled == OPC_TRUE)
		{
		/* The discard message should inform to the ARQ RX module	*/
		/* about the SDU sequence number associated to the discarded*/
		/* BSNs. This is out of the scope od the standard.			*/
		
		/* Read the MAC header information to obtain the 			*/
		/* SDU SEQ number associated with this PDU.					*/
		op_pk_nfd_access (pdu_ptr->pdu_pkptr, "MAC Header", &mac_header_fields_ptr);

#ifndef OPD_NO_DEBUG		
		if (op_prg_odb_ltrace_active ("wimax_arq_seq_disc"))
			{
			char msg1[256];
			sprintf (msg1, "ARQ TX [SDU to Discard]: SDU sequence count[%d] range[%d] PKID[" SIMC_PK_ID_FMT "]", 
				pdu_ptr->arq_tx_ptr->sdu_to_discard.count, pdu_ptr->arq_tx_ptr->sdu_to_discard.range_count,
				op_pk_id (pdu_ptr->pdu_pkptr));
			op_prg_odb_print_major (msg1, OPC_NIL);
			}		
#endif
		
		/* Update the SDU to be discarded only if the SDU number 	*/
		/* contained in the retransmission PDU (to be discarded) is	*/
		/* larger than the current one.								*/
		if (wimax_arq_sdu_number_larger_than (&(mac_header_fields_ptr->sdu_end), &(pdu_ptr->arq_tx_ptr->sdu_to_discard)))
			pdu_ptr->arq_tx_ptr->sdu_to_discard	= mac_header_fields_ptr->sdu_end;
		
#ifndef OPD_NO_DEBUG	
		if (op_prg_odb_ltrace_active ("wimax_arq_seq_disc"))
			{
			char msg1[256];
			
			sprintf (msg1, "Updated ARQ TX [SDU to Discard]: SDU sequence count[%d] range[%d]", 
				pdu_ptr->arq_tx_ptr->sdu_to_discard.count, pdu_ptr->arq_tx_ptr->sdu_to_discard.range_count);
			op_prg_odb_print_major (msg1, OPC_NIL);
			}		
#endif		
		}

#ifndef OPD_NO_DEBUG
	/* DEBUG trace.								*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_disc"))
		{
		char	msg1[256];
		
		sprintf (msg1, "BSN[%d], CID[%d], Src[%s], Dest[%s]", 
			pdu_ptr->arq_tx_ptr->bsn_to_discard, pdu_ptr->arq_tx_ptr->service_flow_ptr->cid, 
			pdu_ptr->arq_tx_ptr->service_flow_ptr->src_node_name_ptr, 
			pdu_ptr->arq_tx_ptr->service_flow_ptr->dest_node_name_ptr );

		op_prg_odb_print_major ("PDU LIFETIME timer expired.", msg1, OPC_NIL);
		}
#endif
	
	/* If the next discard event is not active, schedule it. A 		*/
	/* single discard timer event is scheduled for every ARQ 		*/
	/* connection. The ARQ discard message will carry the latest 	*/
	/* "bsn_to_discard" value.										*/
	if (!op_ev_valid (pdu_ptr->arq_tx_ptr->discard_evhdl))
		{
		/* The lifetime timer has expired, schedule the transmission*/
		/* of the first ARQ discard message after 					*/
		/* ARQ_PURGE_TIMEOUT + 	ARQ_RETRY_TIMEOUT (IEEE Std 		*/
		/* 802.16-2004, 6.3.4.6.2 Transmitter State Machine).		*/
		pdu_ptr->arq_tx_ptr->discard_evhdl = op_intrpt_schedule_call (op_sim_time () + pdu_ptr->arq_tx_ptr->arq_params_ptr->purge_interval_sec 
			+ pdu_ptr->arq_tx_ptr->arq_params_ptr->retry_time_interval_sec, 
			WIMAXC_ARQ_BLOCK_LIFETIME_TIMER_EXPIRES, wimax_arq_pdu_discard_timer_process_call, 
			pdu_ptr->arq_tx_ptr);
		}
	FOUT;
	}

static void
wimax_arq_pdu_discard_timer_process_call (void* arq_tx_vptr, int PRG_ARG_UNUSED (code))
	{
	WimaxT_Arq_Tx_Module_Data* arq_tx_ptr = (WimaxT_Arq_Tx_Module_Data *) arq_tx_vptr;

	/** This function process the end of a discard timer event.	**/
	FIN (wimax_arq_pdu_discard_timer_process_call ());
	
	/* If the value of the next BSN to be discarded is older 	*/
	/* than the current ARQ window start, then do not send the	*/
	/* ARQ discard message.									 	*/
	if (wimax_arq_bsn_greather_than (arq_tx_ptr->wnd_start, arq_tx_ptr->bsn_to_discard)	)
		{
		/* The last BSN to be discarded was already acknowledged*/
		/* skip the discard message generation and end the 		*/
		/* discard timer chain (no more discard messages are 	*/
		/* scheduled for now).									*/
		FOUT;
		}
	
#ifndef OPD_NO_DEBUG
	/* DEBUG trace.								*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_disc"))
		{
		char	msg1[256];
		
		sprintf (msg1, "BSN[%d], CID[%d], Src[%s], Dest[%s]", 
			arq_tx_ptr->bsn_to_discard, arq_tx_ptr->service_flow_ptr->cid, 
			arq_tx_ptr->service_flow_ptr->src_node_name_ptr, 
			arq_tx_ptr->service_flow_ptr->dest_node_name_ptr );

		op_prg_odb_print_major ("PDU discard timer expired.", msg1, OPC_NIL);
		}
#endif
	
	/* Generate the ARQ discard message with the latest BSN to	*/
	/* be discarded (cumulative discard).						*/
	wimax_arq_discard_send (arq_tx_ptr->bsn_to_discard, arq_tx_ptr);

	/* Re-schedule another discard message after 				*/
	/* ARQ_RETRY_TIMEOUT (IEEE Std 802.16-2004, 6.3.4.6.2 		*/
	/* Transmitter State Machine). A discard event is 			*/
	/* scheduled until the "bsn_to_discard" value is older than	*/
	/* the ARQ TX window start. A discard message should be 	*/
	/* retransmitted using the block retransmission interval.	*/
	arq_tx_ptr->discard_evhdl = op_intrpt_schedule_call (op_sim_time () + arq_tx_ptr->arq_params_ptr->retry_time_interval_sec, 
		WIMAXC_ARQ_BLOCK_LIFETIME_TIMER_EXPIRES, wimax_arq_pdu_discard_timer_process_call, 
		arq_tx_ptr);
	
	FOUT;
	}

static void
wimax_arq_discard_send (int bsn_to_discard, WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	Packet* discard_pkptr;
	
	/** Creates and sends an ARQ discard message.	**/
	FIN (wimax_arq_discard_send ());
	
	/* Create the discard packet.					*/
	discard_pkptr = op_pk_create_fmt ("wimax_mgmt_arq_discard");
	
	/* Set all message's fields.					*/
	op_pk_nfd_set_int32 (discard_pkptr, "CID", arq_tx_ptr->service_flow_ptr->cid);
	op_pk_nfd_set_int32 (discard_pkptr, "BSN", bsn_to_discard);
	op_pk_nfd_set_int32 (discard_pkptr, "Packet Role", WIMAX_CONTROL_PACKET);
	op_pk_nfd_set_int32 (discard_pkptr, "Management Message Type", WimaxC_Mac_Mgmt_Arq_Discard);
	op_pk_nfd_set_int32 (discard_pkptr, "Header Type", WIMAX_HT_GENERIC);

	/* Check if in sequence delivery is enabled on	*/
	/* this connection.								*/
	if (arq_tx_ptr->arq_params_ptr != OPC_NIL &&
		arq_tx_ptr->arq_params_ptr->in_sequence_delivery_enabled == OPC_TRUE)
		{
		/* Include the last SDU associated with the		*/
		/* BSN to be discarded. This information is 	*/
		/* needed to handle in-sequence delivery of SDUs*/
		wimax_arq_sdu_sequence_insert (&(arq_tx_ptr->sdu_to_discard), discard_pkptr);
		}
	
	wimax_arq_tx_discard_msg_sent_stat_update (arq_tx_ptr, discard_pkptr, bsn_to_discard);
	
	op_pk_deliver (discard_pkptr, arq_tx_ptr->service_flow_ptr->dest_mac_objid, WIMAX_MAX_FROM_PHY_LAYER);
	
	FOUT;
	}

Boolean
wimax_arq_rx_bsn_processing (Packet* mac_pdu_pkptr, WimaxT_Receiver_Conn_Element* rx_conn_elem_ptr)
	{
	WimaxT_Mac_Header_Fields* 	mac_header_fields_ptr;
	WimaxT_Arq_Rx_Module_Data* 	arq_rx_ptr;	
	WimaxT_Arq_Conn_Parameters* arq_params_ptr;
	int 						bsn_count;
 	
	/** Process the BSNs within the PDU that arrives at	**/
	/** the RX ARQ module.								**/
	FIN (wimax_arq_rx_bsn_processing ());

	/* Obtain the ARQ RX module.						*/
	arq_rx_ptr 		= rx_conn_elem_ptr->arq_rx_module_data_ptr;
	
	/* Get the ARQ parameters.							*/
	arq_params_ptr 	= arq_rx_ptr->arq_params_ptr;	
	
	/* Read the MAC header information to obtain the 	*/
	/* BSNs associated with the PDU.					*/
	op_pk_nfd_access (mac_pdu_pkptr, "MAC Header", &mac_header_fields_ptr);

#ifndef OPD_NO_DEBUG
	/* DEBUG trace.										*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_rx"))
		{
		char msg1[256];
		
		sprintf (msg1, "wnd_start[%d]. Arriving PDU: intial_bsn[%d],  bsn_count[%d], SDU: start[%d.%d] end[%d.%d]", 		
			arq_rx_ptr->wnd_start, mac_header_fields_ptr->bsn_start, mac_header_fields_ptr->bsn_count, 
			mac_header_fields_ptr->sdu_start.range_count, mac_header_fields_ptr->sdu_start.count, 
			mac_header_fields_ptr->sdu_end.range_count, mac_header_fields_ptr->sdu_end.count);			
		op_prg_odb_print_major ("ARQ RX module: Receiving PDU.", msg1, OPC_NIL);
		}
#endif
#ifndef OPD_NO_DEBUG		
	/* DEBUG trace.										*/		
	if (op_prg_odb_ltrace_active ("wimax_arq_bsn_detail"))
		{
		op_prg_odb_print_major ("=========BSN LIST.", OPC_NIL);
		wimax_arq_bsn_list_print (arq_rx_ptr);
		}
#endif
	
	/* Update the received BSN statistics.					*/
	wimax_arq_rx_data_pdu_bsn_stat_update (arq_rx_ptr, 
		(mac_header_fields_ptr->bsn_start + mac_header_fields_ptr->bsn_count - 1) % ARQ_BSN_MODULUS);

		
	/* If the arriving BSNs are older than the ARQ RX 		*/
	/* window start, then ignore them.						*/
	if (wimax_arq_bsn_greather_than (arq_rx_ptr->wnd_start, mac_header_fields_ptr->bsn_start) ||
		wimax_arq_bsn_less_than((arq_rx_ptr->wnd_start + arq_params_ptr->wnd_size) % ARQ_BSN_MODULUS, (mac_header_fields_ptr->bsn_start + mac_header_fields_ptr->bsn_count) % ARQ_BSN_MODULUS))
		{
		FRET (OPC_FALSE);
		}
	
	/* If the initial BSN within the PDU is equal to the 	*/
	/* ARQ window start, this PDU is arriving "in-sequence"	*/
	/* then the window start should be updated.				*/
	if (wimax_arq_bsn_equal(mac_header_fields_ptr->bsn_start, arq_rx_ptr->wnd_start))
		{
		/* In order to update the ARQ RX window start,	 	*/
		/* check if the arriving BSNs are contiguous with	*/
		/* the first pending BSN that arrived not in 		*/
		/* sequence. First check if there are "pending"		*/
		/* BSNs.											*/
		
		/* Check if there are pending BSNs to ACK that 		*/
		/* may be contiguous to the arriving BSN.			*/
		if (wimax_arq_bsn_list_size (arq_rx_ptr) > 0)
			{
			/* Check if the last of the arriving BSNs		*/
			/* is "contiguous" to the next pending BSN		*/
			/* in the list.									*/	
			/* If that is the case then the window start	*/
			/* will advance considering the BSN in the 		*/
			/* list as well.								*/
			bsn_count = wimax_arq_bsn_list_continuity_check (arq_rx_ptr, mac_header_fields_ptr);
			}
		else
			{
			/* No pending BSNs in the list, the window		*/
			/* start will advance only as indicated by		*/
			/* the BSN count within the arriving PDU.		*/
			bsn_count = mac_header_fields_ptr->bsn_count;
			}
		
		/* The expected BSN arrived, move the receiver		*/
		/* window.											*/
		wimax_arq_bsn_increment (&(arq_rx_ptr->wnd_start), bsn_count);

		/* Schedule and ACK message to notify the source	*/	
		/* about the reception of the PDUs.					*/	
		wimax_arq_ack_timer_schedule (rx_conn_elem_ptr->arq_rx_module_data_ptr);
		
#ifndef OPD_NO_DEBUG		
		/* DEBUG trace.										*/		
		if (op_prg_odb_ltrace_active ("wimax_arq_rx"))
			{
			char msg1[256];
		
			sprintf (msg1, "New wnd_start[%d] bsn_count[%d]", arq_rx_ptr->wnd_start, bsn_count);			
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
#endif
#ifndef OPD_NO_DEBUG		
	/* DEBUG trace.										*/		
	if (op_prg_odb_ltrace_active ("wimax_arq_bsn_detail"))
		{
		op_prg_odb_print_major ("=========Final BSN LIST.", OPC_NIL);
		wimax_arq_bsn_list_print (arq_rx_ptr);
		}
#endif
		
		/* A true value means that the set of ARQ blocks	*/
		/* contained in the current PDU must be enqueued	*/
		/* in the reassembly buffer for further 			*/
		/* processing.										*/
		FRET (OPC_TRUE);
		}
	else 
		{
		/* If the arriving BSN is not contiguous to the		*/
		/* window start value, then store it to ACK it		*/
		/* in the future. Also, perform check for 			*/
		/* duplicate BSNs.									*/
		if (!wimax_arq_bsn_list_add (arq_rx_ptr, mac_header_fields_ptr))		
			{
			/* This is a duplicate BSN. The contents of 	*/
			/* this PDU must be destroyed.					*/
			FRET (OPC_FALSE);
			}
		}


#ifndef OPD_NO_DEBUG		
	/* DEBUG trace.										*/		
	if (op_prg_odb_ltrace_active ("wimax_arq_bsn_detail"))
		{
		op_prg_odb_print_major ("=========Final BSN LIST.", OPC_NIL);
		wimax_arq_bsn_list_print (arq_rx_ptr);
		}
#endif
	
	/* The BSNs within the PDU were not duplicate or old.	*/
	FRET (OPC_TRUE);
	}

static Boolean
wimax_arq_bsn_greather_than (int bsn_a, int bsn_b)
	{
	/** This function evaluates the expression "greather than"	**/
	/** between a pair of BSN numbers. BSN numbers move in 		**/
	/** circles: once the maximum BSN is reached (BSN MODULUS), **/
	/** the next value will be 0 (zero). Because of this a 		**/
	/** regular ">" operation cannot be performed.				**/
	/** The expression evaluated here is is equivalent to 		**/
	/** "bsn_a > bsn_b".										**/
	/** OPC_TRUE is returned if bsn_a is more "recent" than 	**/
	/** bsn_b. Otherwise OPC_FALSE is returned.					**/
	FIN (wimax_arq_bsn_greather_than ());
	
	if (((bsn_a > bsn_b) && ((bsn_a - bsn_b) < ARQ_BSN_MODULUS_HALF)) ||
		((bsn_a < bsn_b) && ((bsn_b - bsn_a) > ARQ_BSN_MODULUS_HALF)))
		FRET (OPC_TRUE);
	
	FRET (OPC_FALSE);
	}

static Boolean
wimax_arq_bsn_equal (int bsn_a, int bsn_b)	
	{
	/** This function evaluates the expression "equal to"	**/
	/** between a pair of BSN numbers. 						**/
	/** OPC_TRUE is returned if bsn_a and bsn_b are equal. 	**/
	/** Otherwise OPC_FALSE is returned.					**/
	FIN (wimax_arq_bsn_equal ());
	
	if (bsn_a == bsn_b)
		FRET (OPC_TRUE);

	FRET (OPC_FALSE);
	}
	
static Boolean
wimax_arq_bsn_less_than (int bsn_a, int bsn_b)	
	{
	/** This function evaluates the expression "less than"		**/
	/** between a pair of BSN numbers. BSN numbers move in 		**/
	/** circles: once the maximum BSN is reached (BSN MODULUS), **/
	/** the next value will be 0 (zero). Because of this a 		**/
	/** regular "<" operation cannot be performed.				**/
	/** The expression evaluated here is is equivalent to 		**/
	/** "bsn_a > bsn_b".										**/
	/** OPC_TRUE is returned if bsn_b is more "recent" than 	**/
	/** bsn_a. Otherwise OPC_FALSE is returned.					**/	
	FIN (wimax_arq_bsn_less_than ());
	
	/* Make sure the BSNs are not equal, and that a is not more */
	/* recent than b.											*/
	if ((bsn_a != bsn_b) &&
		!wimax_arq_bsn_greather_than (bsn_a, bsn_b))
		FRET (OPC_TRUE);
		
	FRET (OPC_NIL);	
	}

static void
wimax_arq_bsn_increment (int* bsn_ptr, int amount)
	{
	/** Increase the BSN number within the 		**/
	/** limits defined in the standard.			**/
	FIN (wimax_arq_bsn_increment ());
	
	/* Increase the BSN by the amount indicated	*/
	/* and perform a modulus operation to keep 	*/
	/* its value within the limits of BSN 		*/
	/* numbers [0, 2047] (total of 2048 possible*/
	/* BSNs).									*/
	*bsn_ptr = ((*bsn_ptr) + amount) % ARQ_BSN_MODULUS;
	
	FOUT;
	}

static void
wimax_arq_ack_timer_schedule (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	FIN (wimax_arq_ack_timer_schedule ());

	/* If no ARQ feedback (ACK) is scheduled for 	*/
	/* delivery schedule it now.					*/
	if (!wimax_arq_ack_timer_is_active (arq_rx_ptr))
		{
		wimax_arq_ack_timer_set (arq_rx_ptr);

#ifndef OPD_NO_DEBUG
		/* DEBUG trace.								*/
		if (op_prg_odb_ltrace_active ("wimax_arq_ack"))
			{
			char msg1[256];
	
			sprintf (msg1, "Starting ACK Timer. CID[%d], Source[%s], Dest[%s]", 
				arq_rx_ptr->service_flow_ptr->cid, arq_rx_ptr->service_flow_ptr->src_node_name_ptr,
				arq_rx_ptr->service_flow_ptr->dest_node_name_ptr);			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
#endif		
		
		}

	FOUT;
	}

static Boolean
wimax_arq_ack_timer_is_active (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	Boolean active;
		
	/** Evaluates if the ACK timer associated to 	**/
	/** the indicated ARQ RX module is active.		**/
	FIN (wimax_arq_ack_timer_is_active ());
	
	/* Check if the event handler is active.		*/
	active = op_ev_valid (arq_rx_ptr->arq_feedback_timer_evhdl);
	
	/* Return the status of the event handler.		*/
	FRET (active);
	}

static void
wimax_arq_ack_timer_set (WimaxT_Arq_Rx_Module_Data* arq_rx_module_data_ptr)
	{
	/** Schedules the ACK timer to the next ACK 	**/
	/** interval.									**/
	/** Currently the ACK timer has zero seconds 	**/
	/** delay.										**/
	FIN (wimax_arq_ack_timer_set ());

	/* Schedule the ACK timer (feedback) event.		*/
	arq_rx_module_data_ptr->arq_feedback_timer_evhdl = op_intrpt_schedule_call (op_sim_time () + 
		arq_rx_module_data_ptr->arq_params_ptr->arq_feedback_time_sec, 0, wimax_arq_ack_timer_call, arq_rx_module_data_ptr);
	
	FOUT;
	}

static void
wimax_arq_ack_timer_call (void* arq_rx_module_data_vptr, int PRG_ARG_UNUSED (code))
	{
	WimaxT_Arq_Rx_Module_Data* arq_rx_module_data_ptr = (WimaxT_Arq_Rx_Module_Data *) arq_rx_module_data_vptr;	
	int	bsn_to_ack;
	
	/** Processing performed when the ACK timer expires.	**/
	FIN (wimax_arq_ack_timer_call ());	
	
	/* Compute the latest BSN number that has been received	*/
	/* by this ARQ RX module. A cumulative ACK will be 		*/
	/* generated for it.									*/
	/* The BSN value to ACK is determined based on the 		*/
	/*current value of the RX window start. Consider the 	*/
	/* special case when the window start is 0 (zero) (the	*/
	/* last BSN is ARQ_BSN_MODULUS), otherwise the last 	*/
	/* arrived BSN is equal to the window start minus 1.	*/
	bsn_to_ack = arq_rx_module_data_ptr->wnd_start == 0 ? ARQ_BSN_MODULUS -1 : arq_rx_module_data_ptr->wnd_start - 1;
		
	/* Send the ACK message.								*/	
	wimax_arq_ack_send (bsn_to_ack,	arq_rx_module_data_ptr);

	FOUT;
	}
		
static void
wimax_arq_ack_send (int bsn_to_ack, WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	Packet* ack_pkptr;
	
	/** Creates and send an ARQ feedback message (ACK.	**/
	FIN (wimax_arq_ack_send ());
	
	/* Create the ARQ feedback packet.					*/
	ack_pkptr = op_pk_create_fmt ("wimax_mgmt_arq_feedback");
	
	/* Set the packet fields.							*/
	op_pk_nfd_set_int32 (ack_pkptr, "CID", arq_rx_ptr->service_flow_ptr->cid);
	op_pk_nfd_set_int32 (ack_pkptr, "BSN", bsn_to_ack);
	op_pk_nfd_set_int32 (ack_pkptr, "Packet Role", WIMAX_CONTROL_PACKET);
	op_pk_nfd_set_int32 (ack_pkptr, "Management Message Type", WimaxC_Mac_Mgmt_Arq_Feedback);
	op_pk_nfd_set_int32 (ack_pkptr, "Header Type", WIMAX_HT_GENERIC);
	op_pk_nfd_set_int32 (ack_pkptr, "ACK Type", arq_rx_ptr->arq_params_ptr->ack_type);
	
	/* Selective ack support: Check the type of acknowledgement and if selective, generate appropriate selective ack fields.		*/
	if (arq_rx_ptr->arq_params_ptr->ack_type == cumulative_ack_only)
		{
		/* Nothing else needs to be set.	*/
		}
	else if (arq_rx_ptr->arq_params_ptr->ack_type == cumulative_and_selective_bitmap_ack)
		{
		int									i, j, list_size;
		WimaxT_Arq_Bsn_List_Element*		bsn_ptr;
		int									left_shift_bit = 63;
		OpT_Int64							selective_ack_map = 0;
		OpT_Int64							temp_var = 1;
		int									num_ack_maps = 1;
		OpT_Packet_Size						selective_ack_map_size = 16;
		int									next_bsn_to_ack = bsn_to_ack + 1;	/* This value indicates the next selective BSN to ack.	*/			
		
		/* First we need to determine how many BSNs can be selectively acknowledged. We can acknowledge at most 64 "after" cumulative ack in the BSN field.	*/
		
		/* First access the list of out of sequence BSNs.		*/
		list_size = wimax_arq_bsn_list_size (arq_rx_ptr);
		
		/* We will only continue if we have at least some out of sequence BSNs that can be selectively acknowledged.		*/
		if (list_size > 0)
			{
			for (i = 0; i < list_size; i++)
				{
				/* Access the out of sequence BSN element.			*/
				bsn_ptr = (WimaxT_Arq_Bsn_List_Element*) wimax_arq_bsn_list_access (arq_rx_ptr, i);
				
				/* Start decrementing the left shift bit count. To decrease the count, first we consider the gap between cumulative ack and the beginning of the current element.	*/
				if (bsn_ptr->start >= next_bsn_to_ack)
					left_shift_bit -= (bsn_ptr->start - next_bsn_to_ack);	
				else
					left_shift_bit -= ARQ_BSN_MODULUS - next_bsn_to_ack + bsn_ptr->start;
				
				/* If there are no remaining bits, we are done...exit.									*/
				if (left_shift_bit <= 0)
					break;
				
				/* At this point, the variable selective_bit_count indicates the position of how far we are from the cumulative ack field. We can now start 	*/
				/* setting bits to indicate acks to corresponding BSNs as long as we do not overrun the limit of 64 bits.										*/
				for (j = 0; j < bsn_ptr->count; j++)
					{
					/* set the temp_var 																*/
					temp_var = 1;

					/* Set the appropriate selective_ack_map bit.										*/
					selective_ack_map += (temp_var << left_shift_bit);
					
					/* Adjust the left_shift_bit variable.												*/
					left_shift_bit -= 1;
					
					/* If the remaining_bit_count has reduced to 0, stop. Else continue.				*/
					if (left_shift_bit == 0)
						break;
					}
				
				/* If the left_shift_bit has reduced to 0, exit.										*/
				if (left_shift_bit == 0)
					break;
				
				/* Update the next BSN to ack value.													*/
				next_bsn_to_ack = bsn_ptr->start + bsn_ptr->count;
				}

			/* Compute the number of ack_maps and subsequently, the size of selective ack MAP.			*/
			if (left_shift_bit < 63)
				{
				num_ack_maps = (int) (ceil ((64-left_shift_bit)/16));
				selective_ack_map_size *= num_ack_maps;
				}
			}
		
		/* Set the selective ack specific fields in the packet.											*/
		op_pk_nfd_set_int32 (ack_pkptr, "Number of ACK Maps", num_ack_maps);
		op_pk_nfd_set_int64 (ack_pkptr, "Selective ACK MAP", selective_ack_map);
		op_pk_nfd_size_set (ack_pkptr, "Selective ACK MAP", selective_ack_map_size);
		}
	else if (arq_rx_ptr->arq_params_ptr->ack_type == cumulative_and_selective_block_seq_ack)
		{
		/* OPNET simplification: Type 2 or type 3 block sequence acks can go in each sequence map.		*/
		/* A type 2 sequence MAP can indicate a length of 63 (2 such contiguous ranges) and type 3		*/
		/* indicates a range of 15 (3 such contiguous ranges). It is a difficult problem to optimally	*/
		/* match out of sequence receiver ranges to the block sequence ack ranges. Thus OPNET selects 	*/
		/* only one type of range - type 2.																*/
		int									i, j, list_size;
		WimaxT_Arq_Bsn_List_Element*		bsn_ptr;
		int									last_acked_bsn = bsn_to_ack;
		int									diff_bsn;
		int									total_num_ranges = 0;
		OpT_Int16							bit_sequence_map [4] = {0, 0, 0, 0}; /* A bit sequence MAP of maximum 4 ack maps.	*/ 
		int									num_ack_maps = 0;
		int									selective_ack_map_size = 0;
		OpT_Int64							selective_ack_map = 0;
		
		/* First access the list of out of sequence BSNs.		*/
		list_size = wimax_arq_bsn_list_size (arq_rx_ptr);
		
		/* We will only continue if we have at least some out of sequence BSNs that can be selectively acknowledged.		*/
		if (list_size > 0)
			{
			for (i = 0; i < list_size; i++)
				{
				int				num_ranges;
				int				range_begin;
				int				last_segment_length;
				
				/* Access the out of sequence BSN element.			*/
				bsn_ptr = (WimaxT_Arq_Bsn_List_Element*) wimax_arq_bsn_list_access (arq_rx_ptr, i);
				
				//if (op_prg_odb_ltrace_active ("block_seq_test"))
				//	printf ("\nCumulative ack: %d, selective acknowledgement for block: (start: %d, count: %d)", 
				//		bsn_to_ack, bsn_ptr->start, bsn_ptr->count);
				
				/* It is obvious that bsn_ptr->start_bsn and last_acked_bsn are NOT the same. Calculate the difference of BSNs.	*/
				if (last_acked_bsn < bsn_ptr->start - 1)
					diff_bsn = bsn_ptr->start - 1 - last_acked_bsn;
				else
					diff_bsn = bsn_ptr->start - 1 + (ARQ_BSN_MODULUS - last_acked_bsn);
				
				/* For the default type 2 bit sequence map, find out how many contiguous ranges are needed to represent the above diff_bsn.	*/
				num_ranges = (int) (ceil ((double) diff_bsn/63));
				
				/* Compute the length of the last segment. Length of all earlier segments is by default 63.				*/
				/* Consider the special case that last segment length can be exactly 63, in which case, mod must not be taken.	*/
				if ((int) (fmod ((double) diff_bsn, 63.0)) != 0)
					last_segment_length = (int) (fmod ((double) diff_bsn, 63.0));
				else
					last_segment_length = 63;
				
				/* Cache the beginning of range sequences. Begining of the upcoming sequence is the next available range.*/
				range_begin = total_num_ranges + 1;
				
				/* Update how many total contiguous ranges have been recorded so far.									*/
				total_num_ranges += num_ranges;
				
				/* For a type-2 bitmap, total_num_ranges cannot exceed 8. So clip the value at 8.						*/
				if (total_num_ranges > 8)
					{
					total_num_ranges = 8;
					
					/* Since we have more ranges that previously thought, adjust the last_segment_length to 63 again.	*/
					last_segment_length = 63;
					}
				
				/* Now construct the bitmap sequence map. The first bit of each sequence map is 0 and the last bit is reserved.	*/
				/* The remaining bits are to be filled. We need to carefully access the correct bitmap sequence map and fill in */
				/* the appropriate bits accordingly.																			*/			
				for (j = range_begin; j <= total_num_ranges; j++)
					{
					int					sequence_length;
					
					/* Calculate the sequence length which is not 63 only for the last sequence.			*/
					if (j == total_num_ranges)
						sequence_length = last_segment_length;
					else
						sequence_length = 63;
					
					/* Determine if we want bits 4-9 or 10-15. Let bits 4-9 denote range1 (j odd) and 10-15 denote range2 (j even)	*/
					if (fmod ((double) j, 2.0) == 0)
						{
						/* Set bits 10-15 to the length of the sequence.								*/
						bit_sequence_map [(int) (ceil((double) j/2) - 1)] += (sequence_length << 1);
						}
					else
						{
						/* Set bits 4-9 to the length of the sequence.									*/
						bit_sequence_map [(int) (ceil((double) j/2) - 1)] += (sequence_length << 7);
						}
					}
				
				/* Stop processing more out of sequence receiver elements if we have exceeded 8 total ranges.	*/
				if (total_num_ranges == 8)
					break;
				
				/* Update last acked bsn and diff_bsn.					*/
				last_acked_bsn = bsn_ptr->start - 1;
				diff_bsn = bsn_ptr->count;
				
				/* For the default type 2 bit sequence map, find out how many contiguous ranges are needed to represent the above diff_bsn.	*/
				num_ranges = (int) (ceil ((double) diff_bsn/63));
				
				/* Compute the length of the last segment. Length of all earlier segments is by default 63.				*/
				/* Consider the special case that last segment length can be exactly 63, in which case, mod must not be taken.	*/
				if ((int) (fmod ((double) diff_bsn, 63.0)) != 0)
					last_segment_length = (int) (fmod ((double) diff_bsn, 63.0));
				else
					last_segment_length = 63;
				
				/* Cache the beginning of range sequences. Begining of the upcoming sequence is the next available range.*/
				range_begin = total_num_ranges + 1;
				
				/* Update how many total contiguous ranges have been recorded so far.									*/
				total_num_ranges += num_ranges;
				
				/* For a type-2 bitmap, total_num_ranges cannot exceed 8. So clip the value at 8.						*/
				if (total_num_ranges > 8)
					{
					total_num_ranges = 8;
					
					/* Since we have more ranges that previously thought, adjust the last_segment_length to 63 again.	*/
					last_segment_length = 63;
					}
				
				/* Now construct the bitmap sequence map. The first bit of each sequence map is 0 and the last bit is reserved.	*/
				/* The remaining bits are to be filled. We need to carefully access the correct bitmap sequence map and fill in */
				/* the appropriate bits accordingly.																			*/			
				for (j = range_begin; j <= total_num_ranges; j++)
					{
					int					sequence_length;
					int					ack_bit = 1;

					/* Find the sequence range first, which is not 63 only for the last sequence.	*/
					if (j == total_num_ranges)
						sequence_length = last_segment_length;
					else
						sequence_length = 63;
					
					/* Determine if we want bits 4-9 or 10-15. Let bits 4-9 denote range1 (j odd) and 10-15 denote range2 (j even)	*/
					if (fmod ((double) j, 2.0) == 0)
						{
						/* Set bits 10-15 to the length of the sequence.								*/
						bit_sequence_map [(int) (ceil((double) j/2) - 1)] += (sequence_length << 1);
						
						/* Since we are acking this sequence, we must set the 3rd bit from the left to 1 to indicate ACK.	*/
						bit_sequence_map [(int) (ceil((double) j/2) - 1)] += (ack_bit << 13);
						}
					else
						{
						/* Set bits 4-9 to the length of the sequence.									*/
						bit_sequence_map [(int) (ceil((double) j/2) - 1)] += (sequence_length << 7);
						
						/* Since we are acking this sequence, we must set the 2rd bit from the left to 1 to indicate ACK.	*/
						bit_sequence_map [(int) (ceil((double) j/2) - 1)] += (ack_bit << 14);
						}
					}
				

				/* Update last acked bsn 							*/
				last_acked_bsn = bsn_ptr->start + bsn_ptr->count - 1;

				/* Calculate how many ack maps are used and the length of sequence map field.			*/
				num_ack_maps = (int) (ceil (total_num_ranges/2));
				selective_ack_map_size = 16 * num_ack_maps;
				
				/* Finally concatenate the 4 16-bit integers to create the 64 bit bit sequence map.	*/
				selective_ack_map = bit_sequence_map [0];
				selective_ack_map = selective_ack_map << 16;
				selective_ack_map += bit_sequence_map [1];
				selective_ack_map = selective_ack_map << 16;
				selective_ack_map += bit_sequence_map [2];
				selective_ack_map = selective_ack_map << 16;
				selective_ack_map += bit_sequence_map [3];
				
				/* Stop processing more out of sequence receiver elements if we have exceeded 8 total ranges.	*/
				if (total_num_ranges == 8)
					break;
				}
			}
		
		/* We have constructed the bit sequence MAP. Fill in the packet fields now.					*/
		op_pk_nfd_set_int32 (ack_pkptr, "Number of ACK Maps", num_ack_maps);
		op_pk_nfd_set_int64 (ack_pkptr, "Selective ACK MAP", selective_ack_map);
		op_pk_nfd_size_set (ack_pkptr, "Selective ACK MAP", selective_ack_map_size);

		}
	else
		{
		/* Unknown type, end simulation.																*/
		op_sim_error (OPC_SIM_ERROR_ABORT, "Ending simulation from wimax_arq_ack_send", "Unknown type of ARQ ACK type encountered.");
		}
		
	
	/* Update the corresponding statistics.				*/
	wimax_arq_tx_feedback_msg_sent_stat_update (arq_rx_ptr, ack_pkptr, bsn_to_ack);

	/* Deliver the feedback message to the ARQ TX module.*/
	op_pk_deliver (ack_pkptr, arq_rx_ptr->service_flow_ptr->src_mac_objid, WIMAX_MAX_FROM_PHY_LAYER);
	
	FOUT;
	}

void
wimax_arq_feedback_processing (Packet* ack_pkptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	int							cid;
	int							bsn_to_ack;
	WimaxT_Arq_Tx_Module_Data* 	arq_tx_ptr;	
	WimaxT_Arq_Conn_Parameters* arq_params_ptr;
	WimaxT_Shaper_Queue_Elem*	sq_elem_ptr;
	WimaxT_Conn_Queue*			q_ptr;
	int							wnd_free_blocks;
	int							mac_overhead;
	int							wnd_limit;
	int							ack_type;
	OpT_Int64					selective_ack_map;
	
	/** This function builds a PDU extracting SDU blocks	**/
	/** the DATA Q. The MAC PDU payload and subheaders are	**/
	/** determined by the size of the grant and the SDUs in **/
	/** the DATA Q.											**/
	/** Fragmentation and packing are perfomed as needed 	**/
	/** based on the grant size.							**/
	FIN (wimax_arq_feedback_processing ());

	op_pk_nfd_get_int32 (ack_pkptr, "CID", &cid);

	/* Use the CID as a key into a hash of shaper-queue elements */
	/* in order to find the shaper-queue for the CID connection. */
	sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_info_ptr->mux_ptr, cid); 
	
	if (sq_elem_ptr == OPC_NIL) 
		op_sim_end ("ARQ cannot locate the connection for the arriving ACK", "","","");

	/* Access the DATA queue.								*/
	q_ptr = sq_elem_ptr->queue_ptr;
	
	/* Access the ARQ TX module.							*/
	arq_tx_ptr = sq_elem_ptr->arq_tx_module_data_ptr;
	
	/* Access the ARQ parameters.							*/
	arq_params_ptr = arq_tx_ptr->arq_params_ptr;

	/* Read the BSN that is acknowledged in this ARQ 		*/
	/* feedback message.									*/
	op_pk_nfd_get_int32 (ack_pkptr, "BSN", &bsn_to_ack);
	
	/* Selective ack: Read the bitmap of selective acknowledgements that came in this message.	*/
	/* Depending upon the type of the ARQ, selective ACK is processed.							*/
	op_pk_nfd_get_int32 (ack_pkptr, "ACK Type", &ack_type);
	
	/* Selective ACK bitmap: We only need to get the 64bit integer.			*/
	if ((ack_type == cumulative_and_selective_bitmap_ack) || (ack_type == cumulative_and_selective_block_seq_ack))
		op_pk_nfd_get_int64 (ack_pkptr, "Selective ACK MAP", &selective_ack_map);	
	
	/* The ARQ message is no longer needed.					*/
	op_pk_destroy (ack_pkptr);
	
#ifndef OPD_NO_DEBUG	
	/* Debug trace .										*/
	if (op_prg_odb_ltrace_active ("wimax_bwr_ack"))
		{
		char	msg [256]; 

		sprintf (msg, "ACK_BSN [%d] tx WND START [%d]  CID[%d]", 
			bsn_to_ack, arq_tx_ptr->wnd_start, sq_elem_ptr->service_flow_ptr->cid);
		op_prg_odb_print_major ("-----ARQ Feedback received ----", msg, OPC_NIL); 
		}
#endif
	/* Make sure the BSN is not older than the window start.*/
	if (!wimax_arq_bsn_greather_than (bsn_to_ack, arq_tx_ptr->wnd_start) && (bsn_to_ack != arq_tx_ptr->wnd_start))
		{
		/* Old BSN, ignore the ACK.							*/
		FOUT;
		}
	
	/* The BSN indicated by the ACK msg is more recent		*/
	/* than the wnd_start (previous check). Now, 			*/
	/* evaluate the actual numbers (not consdering the		*/
	/* wraping).											*/
	if (arq_tx_ptr->wnd_start > bsn_to_ack)
		{
		/* This means that the window is wraping around		*/
		/* the MAX BSN number allowed.						*/
		
		/* Get the difference between the BSNs.				*/
		wnd_free_blocks = (ARQ_BSN_MODULUS - arq_tx_ptr->wnd_start) + bsn_to_ack + 1;
		}
	else
		{
		wnd_free_blocks	= bsn_to_ack - arq_tx_ptr->wnd_start + 1;
		}

	/* Compute the window limit.							*/
	wnd_limit = arq_tx_ptr->wnd_start;
	wimax_arq_bsn_increment (&wnd_limit, arq_tx_ptr->arq_params_ptr->wnd_size - 1);	
	
	/* Increase the TX ARQ window start value by the 		*/
	/* number of BSNs arriving.								*/
	wimax_arq_tx_wnd_start_update (arq_tx_ptr, wnd_free_blocks);
	
	/* Flush all PDUs older than the new window start.		*/
	wimax_arq_retx_q_flush_older_than_wnd_start (arq_tx_ptr);	
	
	/* Selective ACK: There are some intermediate BSNs acknowledged in the bitmap. Those retransmission PDUs will be destroyed as well.	*/
	if (ack_type == cumulative_and_selective_bitmap_ack)
		wimax_arq_retx_q_flush_selective_bitmap_ack (arq_tx_ptr, selective_ack_map);
	else if (ack_type == cumulative_and_selective_block_seq_ack)
		wimax_arq_retx_q_flush_selective_block_seq_ack (arq_tx_ptr, selective_ack_map);
	
	/* If the next BSN has not reached the window limit		*/
	/* then no need to generate BWRs at this time.			*/
	if (!wimax_arq_bsn_greather_than (arq_tx_ptr->next_bsn_bwr, wnd_limit))	
		{
		/* The end of the window has not been reached		*/
		/* there is not need to produce BWRs.				*/
		FOUT;
		}
	
#ifndef OPD_NO_DEBUG	
	/* Debug trace .										*/
	if (op_prg_odb_ltrace_active ("wimax_bwr_ack"))
		{
		char	msg [256]; 

		sprintf (msg, "wnd_free_blocks [%d]", wnd_free_blocks);
		op_prg_odb_print_minor (msg, OPC_NIL); 
		}
#endif			
		
	/* Check if there are SDUs in the DATA Q.				*/
	if ((oms_buffer_num_elements_get (q_ptr->buffer) <= 0) && arq_tx_ptr->next_sdu_bwr_info.rem_blocks == -1)
		{
		/* There are no more SDUs in the DATA Q, and		*/
		/* the segmentation buffer is also empty.			*/
		FOUT;
		}
		
	if ((oms_buffer_num_elements_get (q_ptr->buffer)) > 0 && 
		(wnd_free_blocks > 0) && 
		(arq_tx_ptr->next_sdu_bwr_info.q_position == WimaxT_Sdu_Pos_Invalid))
		{	
		/* Read the information of the next SDU in 			*/
		/* the DATA Q.										*/
		wimax_arq_next_sdu_info_get (&(arq_tx_ptr->next_sdu_bwr_info), sq_elem_ptr);
		}
	
	/* Generate BWRs until the window limit is reached.		*/	
	while ((arq_tx_ptr->next_sdu_bwr_info.q_position < oms_buffer_num_elements_get (q_ptr->buffer)) &&
		(wnd_free_blocks > 0) && arq_tx_ptr->next_sdu_bwr_info.q_position != WimaxT_Sdu_Pos_Invalid)
		{
		/* If arq_tx_ptr->next_sdu_bwr_info.q_position == -2), it means 		*/
		/* that the next ARQ block is within an SDU that have been partially	*/
		/* transmitted. Meaning, it resides into the segmentation buffer (it is	*/
		/* no longer in the DATA Q). Then we should start by generating a BWR	*/
		/* for the remainders blocks in the SDU. Then if more SDUs in the DATA Q*/
		/* continue with the corresponding BWRs until the WND limit is reached.	*/

		/* Check if there are enough free blocks in the window for the next SDU.*/
		if (wnd_free_blocks >= arq_tx_ptr->next_sdu_bwr_info.rem_blocks)
			{
			/* Increase the next BSN value (for BWRs).		*/
			wimax_arq_bsn_increment (&(arq_tx_ptr->next_bsn_bwr), arq_tx_ptr->next_sdu_bwr_info.rem_blocks);
			
			/* Update the available blocks within the window.*/
			wnd_free_blocks -= arq_tx_ptr->next_sdu_bwr_info.rem_blocks;
			
			/* Compute the MAC overhead. Account for 		*/
			/* potential fragmentation.						*/
			mac_overhead = MAC_HEADER_SIZE_BYTES + WIMAXC_MAC_CRC32_OVERHEAD_BYTES + WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BYTES + arq_tx_ptr->arq_params_ptr->block_size;

#ifndef OPD_NO_DEBUG			
			/* Debug trace .								*/
			if (op_prg_odb_ltrace_active ("wimax_bwr_ack"))
				{
				char	msg [256]; 

				sprintf (msg, "Full BWR Sent [%f] bytes.  CID[%d]", 
					(arq_tx_ptr->next_sdu_bwr_info.rem_size + mac_overhead), sq_elem_ptr->service_flow_ptr->cid);
				op_prg_odb_print_major (msg, OPC_NIL); 
				}
#endif

			/* Create and insert a new BWR into the 		*/
			/* bandwidth request queue.						*/
			wimax_support_bw_request_insert (sq_elem_ptr, (int) ((arq_tx_ptr->next_sdu_bwr_info.rem_size + mac_overhead) * 8));
			
			/* Read the information of the next SDU in 		*/
			/* the DATA Q.									*/
			wimax_arq_next_sdu_info_get (&(arq_tx_ptr->next_sdu_bwr_info), sq_elem_ptr);
			}
		else
			{
			/* Compute the MAC overhead. Account for 		*/
			/* potential fragmentation.						*/
			mac_overhead = MAC_HEADER_SIZE_BYTES + WIMAXC_MAC_CRC32_OVERHEAD_BYTES + WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BYTES;			
			
#ifndef OPD_NO_DEBUG			
			/* Debug trace .								*/
			if (op_prg_odb_ltrace_active ("wimax_bwr_ack"))
				{
				char	msg [256]; 

				/* Create a string that contains the buffer size in packets and bytes.	*/
				sprintf (msg, "Partial BWR Sent [%f] bytes. wnd_free_blocks[%d], BWR_size[%d], CID[%d]", 
					(arq_tx_ptr->next_sdu_bwr_info.rem_size + mac_overhead), wnd_free_blocks, 
					(arq_params_ptr->block_size * wnd_free_blocks) + mac_overhead, sq_elem_ptr->service_flow_ptr->cid);
				op_prg_odb_print_major (msg, OPC_NIL); 
				}
#endif
			/* Create and insert a new BWR into the 		*/
			/* bandwidth request queue.						*/
			wimax_support_bw_request_insert (sq_elem_ptr, (int) (((arq_params_ptr->block_size * wnd_free_blocks) + mac_overhead) * 8));
			
			/* Update the information about the part of the	*/
			/* SDU for which we did not requested bandwidth.*/
			wimax_arq_next_sdu_info_remainder_update (&(arq_tx_ptr->next_sdu_bwr_info), 
							wnd_free_blocks * arq_params_ptr->block_size, wnd_free_blocks);

			/* Increase the next BSN.						*/
			wimax_arq_bsn_increment (&(arq_tx_ptr->next_bsn_bwr), wnd_free_blocks);

			break;
			}
		}
		
	FOUT;	
	}

static WimaxT_Arq_Bsn_List_Element*
wimax_arq_bsn_element_create (int start, int count, WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	WimaxT_Arq_Bsn_List_Element* bsn_elem_ptr;
	
	FIN (wimax_arq_bsn_element_create ());
	
	/* Allocate the memory used by this BSN element.			*/
	bsn_elem_ptr = (WimaxT_Arq_Bsn_List_Element *) op_prg_pmo_alloc (arq_bsn_list_element_pmh);

	bsn_elem_ptr->start = start;
	bsn_elem_ptr->count = count;
	bsn_elem_ptr->arq_rx_module_data_ptr = arq_rx_ptr;
 	
	/* If the Purge timer value is 0, it should be considered	*/
	/* disabled (infinity).	Do not start it in that case.		*/		
	if (arq_rx_ptr->arq_params_ptr->purge_interval_sec > 0)
		{
		bsn_elem_ptr->purge_evhdl = op_intrpt_schedule_call (op_sim_time() + arq_rx_ptr->arq_params_ptr->purge_interval_sec, 0, wimax_arq_purge_timer_call, bsn_elem_ptr);

#ifndef OPD_NO_DEBUG
		/* DEBUG trace.											*/
		if (op_prg_odb_ltrace_active ("wimax_arq_purge"))
			{
			char msg1[256];
	
			sprintf (msg1, "Starting PURGE Timer. CID[%d], Source[%s], Dest[%s], Time[%.12f]", 
				arq_rx_ptr->service_flow_ptr->cid, arq_rx_ptr->service_flow_ptr->src_node_name_ptr,
				arq_rx_ptr->service_flow_ptr->dest_node_name_ptr,
				op_sim_time() + arq_rx_ptr->arq_params_ptr->purge_interval_sec);			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
#endif		
		}
		
	FRET(bsn_elem_ptr);
	}

static void
wimax_arq_bsn_element_sdu_info_add (WimaxT_Arq_Sdu_Number start, WimaxT_Arq_Sdu_Number end, WimaxT_Arq_Bsn_List_Element* bsn_elem_ptr)
	{
	FIN (wimax_arq_bsn_element_sdu_info_add ());
	
	bsn_elem_ptr->sdu_start = start;
	bsn_elem_ptr->sdu_end = end;

	FOUT;
	}


static void
wimax_arq_bsn_element_destroy (WimaxT_Arq_Bsn_List_Element** bsn_elem_pptr)
	{
	
	/** Destroys a BSN element.				**/
	FIN (wimax_arq_bsn_element_destroy ());
	
	/* Verify that the element exists.		*/
	if ((*bsn_elem_pptr) == OPC_NIL)
		FOUT;
	
	/* Check if a valid event is associated	*/
	/* with this element.					*/
	if (op_ev_valid ((*bsn_elem_pptr)->purge_evhdl) &&
		!op_ev_equal (op_ev_current(), (*bsn_elem_pptr)->purge_evhdl))
		{
		/* Destroy the event.				*/
		op_ev_cancel ((*bsn_elem_pptr)->purge_evhdl); 
		}

	/* Deallocate the memory used by the 	*/
		/* BSN element.						*/
	op_prg_mem_free (*bsn_elem_pptr);	
	
	
	FOUT;
	}

static void
wimax_arq_purge_timer_call (void* bsn_elem_vptr, int PRG_ARG_UNUSED (code))
	{
	WimaxT_Arq_Bsn_List_Element* 	expired_bsn_elem_ptr = (WimaxT_Arq_Bsn_List_Element *) bsn_elem_vptr;
	WimaxT_Arq_Bsn_List_Element* 	bsn_ptr;
	WimaxT_Arq_Rx_Module_Data* 		arq_rx_ptr;	
	int 							list_size;
	int 							pos;
		
	FIN (wimax_arq_purge_timer_call ());	
	
	/* Obtain the ARQ RX module that corresponds to the 	*/
	/* BSNs for which the PURGE timer just expired.			*/
	arq_rx_ptr	= expired_bsn_elem_ptr->arq_rx_module_data_ptr;	

	/* If the last BSN value in the BSN element is older 	*/
	/* than the ARQ RX window start just ignore this call.	*/
	if (wimax_arq_bsn_greather_than (arq_rx_ptr->wnd_start, 
				(expired_bsn_elem_ptr->start + expired_bsn_elem_ptr->count) % ARQ_BSN_MODULUS))
		{
		FOUT;
		}

	/* If no BSN elements exist, then ignore this call.		*/
	if ((list_size = wimax_arq_bsn_list_size (arq_rx_ptr)) == 0)
		{
		FOUT;
		}

	/* Access the first BSN element within the list.		*/
	bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, 0);	
	
	/* If the first BSN element is never than the expired	*/
	/* one, ignore the call.								*/
	if (wimax_arq_bsn_greather_than (bsn_ptr->start, (
		expired_bsn_elem_ptr->start + expired_bsn_elem_ptr->count) % ARQ_BSN_MODULUS))			
		FOUT;
	
#ifndef OPD_NO_DEBUG
	/* DEBUG trace.								*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_purge"))
		{
		char msg1[256];
	
		sprintf (msg1, "PURGE Processing. CID[%d], Expired BSN start[%d] count[%d]", 
		arq_rx_ptr->service_flow_ptr->cid, expired_bsn_elem_ptr->start, expired_bsn_elem_ptr->count);			
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
#endif
	
#ifndef OPD_NO_DEBUG		
	/* DEBUG trace.										*/		
	if (op_prg_odb_ltrace_active ("wimax_arq_purge_detail"))
		{
		op_prg_odb_print_major ("=========BSN LIST.", OPC_NIL);
		wimax_arq_bsn_list_print (arq_rx_ptr);
		}
#endif
	
	/* Browse thorugh the BSN elements, looking for the one	*/
	/* that scheduled this call.							*/
	for (pos = 0; pos < list_size; pos++)
		{
		bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, pos);
		
#ifndef OPD_NO_DEBUG
		/* DEBUG trace.										*/
		if (op_prg_odb_ltrace_active ("wimax_arq_purge"))
			{
			char msg1[256];
	
			sprintf (msg1, "[%d]-> BSN start[%d] count[%d]", 
				pos, bsn_ptr->start, bsn_ptr->count);			
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
#endif		
		/* first element in the list.						*/	
		if (bsn_ptr->start == expired_bsn_elem_ptr->start ||
			wimax_arq_bsn_greather_than (((bsn_ptr->start + bsn_ptr->count) % ARQ_BSN_MODULUS),
										((expired_bsn_elem_ptr->start + expired_bsn_elem_ptr->count - 1) % ARQ_BSN_MODULUS)))
			{
			/* Update the ARQ RX window start..				*/
			arq_rx_ptr->wnd_start = (bsn_ptr->start + bsn_ptr->count) % ARQ_BSN_MODULUS;

			/* The expected SDU is now one after the 		*/
			/* SDU sequence number specified in the BSN 	*/
			/* element about to be dropped.					*/
			wimax_arq_sdu_number_increase (&(bsn_ptr->sdu_end), 1);
					
#ifndef OPD_NO_DEBUG
			/* DEBUG trace.									*/
			if (op_prg_odb_ltrace_active ("wimax_arq_purge"))
				{
				char msg1[256];
	
				sprintf (msg1, "Old Next SDU [%d.%d]     New Next SDU [%d.%d]", 
					arq_rx_ptr->next_sdu.range_count, arq_rx_ptr->next_sdu.count, bsn_ptr->sdu_end.range_count, bsn_ptr->sdu_end.count);			
				op_prg_odb_print_minor (msg1, OPC_NIL);
				}
#endif					
			arq_rx_ptr->next_sdu = 	bsn_ptr->sdu_end; 
			
			/* Remove the first element in the list and 	*/
			/* deallocate its memory.						*/	
			bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_remove (arq_rx_ptr, 0);
			wimax_arq_bsn_element_destroy (&bsn_ptr);

			/* Schedule the next ACK message.				*/
			wimax_arq_ack_timer_schedule (arq_rx_ptr);

			/* Write a statistics with the purge expiration.*/
			wimax_arq_tx_purge_stat_update (arq_rx_ptr);

#ifndef OPD_NO_DEBUG
			/* DEBUG trace.									*/
			if (op_prg_odb_ltrace_active ("wimax_arq_purge"))
				{
				op_prg_odb_print_minor ("**** Scheduling ACK *****", OPC_NIL);
				}
#endif			
			FOUT;
			}
		}

#ifndef OPD_NO_DEBUG
	/* DEBUG trace.											*/
	if (op_prg_odb_ltrace_active ("wimax_arq_purge"))
		{
		op_prg_odb_print_minor ("**** CANCEL PURGE *****", OPC_NIL);
		}
#endif
	
	FOUT;
	}

static void
wimax_arq_bsn_list_insert_position (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, WimaxT_Arq_Bsn_List_Element* bsn_ptr, int pos)
	{
	/** Inserts an element of the arrived BSN's list	**/
	/** into the specified position.					**/
	FIN (wimax_arq_bsn_list_insert_position ());
	
	/* Insert element in the indicated position.		*/	
	op_prg_list_insert (arq_rx_ptr->rx_bsn_lptr, bsn_ptr, pos);
	
	FOUT;
	}

static WimaxT_Arq_Bsn_List_Element*
wimax_arq_bsn_list_remove (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, int pos)
	{
	WimaxT_Arq_Bsn_List_Element* bsn_ptr;

	/** Remove an element of the arrived BSN's list	**/
	/** from the specified position.				**/
	FIN (wimax_arq_bsn_list_remove ());

	/* Remove the BSN element.						*/
	bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) op_prg_list_remove (arq_rx_ptr->rx_bsn_lptr, pos);
	
	/* Return the removed element to the caller.	*/
	FRET (bsn_ptr);
	}

static WimaxT_Arq_Bsn_List_Element*
wimax_arq_bsn_list_access (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, int pos)
	{
	WimaxT_Arq_Bsn_List_Element* bsn_ptr;

	/** Access an element of the arrived BSN's list	**/
	/** from the specified position.				**/
	FIN (wimax_arq_bsn_list_access ());

	/* Access the BSN element.						*/
	bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) op_prg_list_access (arq_rx_ptr->rx_bsn_lptr, pos);
	
	/* Return the element to the caller.			*/
	FRET (bsn_ptr);
	}

static void
wimax_arq_bsn_list_create (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	FIN (wimax_arq_bsn_list_create ());
	
	arq_rx_ptr->rx_bsn_lptr = (List *) op_prg_list_create ();
	
	FOUT;
	}

static void
wimax_arq_bsn_list_flush (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	int								index;
	int								list_size;
	WimaxT_Arq_Bsn_List_Element*	bsn_elem_ptr;	
	
	/** This function flushes the list of pendig	**/
	/** BSNs at the ARQ RX module.					**/
	FIN (wimax_arq_bsn_list_flush ());
	
	/* Verify that the list pointer is valid.		*/
	if (arq_rx_ptr->rx_bsn_lptr == OPC_NIL)
		FOUT;
	
	/* If the list is empty stop processing.		*/
	if ((list_size = op_prg_list_size (arq_rx_ptr->rx_bsn_lptr)) == 0)
		FOUT;
	
	/* Loop through the entire list and destroy each*/
	/* element.										*/
	for (index = 0; index < list_size; index++)
		{
		/* Remove the next element from the list.	*/
		bsn_elem_ptr= (WimaxT_Arq_Bsn_List_Element *) op_prg_list_remove (arq_rx_ptr->rx_bsn_lptr, OPC_LISTPOS_HEAD);
		
		/* Destroy the associated purge timer, if 	*/
		/* valid.									*/
		op_ev_cancel_if_pending (bsn_elem_ptr->purge_evhdl);
		
		/* Deallocate the memory used by this 		*/
		/* element.									*/
		op_prg_mem_free (bsn_elem_ptr);
		}
	
	FOUT;
	}

static int
wimax_arq_bsn_list_size (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	int								element_count;
	
	/** Reads and returns the size of the BSN's	**/
	/** list.									**/
	FIN (wimax_arq_bsn_list_size ());
	
	/* Obtain the number of elements in the 	*/
	/* list.									*/
	element_count = op_prg_list_size (arq_rx_ptr->rx_bsn_lptr);
	
	/* Return the number of elements to the 	*/
	/* caller.									*/
	FRET (element_count);
	}
	
static Boolean
wimax_arq_bsn_list_add (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, WimaxT_Mac_Header_Fields* mac_hdr_ptr)
	{
	WimaxT_Arq_Conn_Parameters* 	arq_params_ptr;
	WimaxT_Arq_Bsn_List_Element*	bsn_ptr;
	WimaxT_Arq_Bsn_List_Element*	prev_bsn_ptr;	
	WimaxT_Arq_Bsn_List_Element*	next_bsn_ptr;		
	int								list_size, pos;	
	
	/** Inserts the indicated BSN numbers into a list	**/
	/** of BSNs waiting to be acknowledged.				**/ 
	FIN (wimax_arq_bsn_list_add ());
	
	/* Access the ARQ RX module.						*/
	arq_params_ptr 	= arq_rx_ptr->arq_params_ptr;	
	
#ifndef OPD_NO_DEBUG		
	/* DEBUG trace.										*/		
	if (op_prg_odb_ltrace_active ("wimax_arq_bsn"))
		{
		op_prg_odb_print_major ("ARQ RX inserting BSN.", OPC_NIL);
		wimax_arq_bsn_list_print (arq_rx_ptr);
		}
#endif
	
	/* Check if the list already exists.				*/
	if ((list_size = wimax_arq_bsn_list_size (arq_rx_ptr)) == 0)
		{
		/* No BSNs in the out of sequence list. Insert	*/
		/* a new element.								*/

		/* Create list element.							*/
		bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_element_create 
			(mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count, arq_rx_ptr);
			
		/* Insert SDU sequence information in the BSN 	*/
		/* elements. 									*/
		wimax_arq_bsn_element_sdu_info_add (mac_hdr_ptr->sdu_start, mac_hdr_ptr->sdu_end, bsn_ptr);		
	
		/* Insert in the list.							*/
		wimax_arq_bsn_list_insert_position (arq_rx_ptr, bsn_ptr, 0);
		
#ifndef OPD_NO_DEBUG		
		/* DEBUG trace.										*/		
		if (op_prg_odb_ltrace_active ("wimax_arq_bsn"))
			{
			char msg1[256];
		
			sprintf (msg1, "Arriving BSN_start[%d] count[%d]", mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count);			
			op_prg_odb_print_minor ("RX list empty, inserting:", msg1, OPC_NIL);
			}
#endif
				
		FRET (OPC_TRUE);
		}
	 else		/* A list of out-of-sequence BSNs exists*/
		 		/* Carefully add the arriving BSN blocks*/
		 		/* to the list.							*/
		 {
		 /* Consider these cases:						*/
		 /*  a) Arriving BSN is equal to a BSN in the 	*/
		 /*     list. Then this is a duplicate. Drop	*/
		 /*     arriving PDU (FRET OPC_FALSE).			*/
		 /*  a) A new element is added (arriving BSN	*/
		 /* 	blocks are not contigous to any existing*/
		 /*		BSNs in the list.						*/
		 /*	b) The arriving BSN information is combined	*/
		 /*   	with one existing element of the list	*/	
		 /* 	(the arriving blocks are continous to 	*/
		 /* 	one existing element).					*/
		 /* c)	The arriving BSN information is combined*/
		 /* 	with two exsiting elements. The arriving*/
		 /* 	blocks fill entirely a gap between two	*/
		 /* 	existing elements. In this case the two	*/
		 /* 	existing blocks are merged toghether.	*/
		 
		 for (pos = 0; pos < list_size; pos++)
			 {
			 bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, pos);
			 
#ifndef OPD_NO_DEBUG		
			 /* DEBUG trace.										*/		
			 if (op_prg_odb_ltrace_active ("wimax_arq_bsn"))
				 {
				 char msg1[256];
		
				 sprintf (msg1, "Accessing BSN_start[%d] count[%d] Index[%d]", 
					 bsn_ptr->start, bsn_ptr->count, pos);			
				 op_prg_odb_print_major (msg1, OPC_NIL);
				 }
#endif			 
			 if (bsn_ptr->start == mac_hdr_ptr->bsn_start ||
				 (!wimax_arq_bsn_greather_than (bsn_ptr->start, mac_hdr_ptr->bsn_start) &&
				  wimax_arq_bsn_greather_than ((bsn_ptr->start + bsn_ptr->count) % ARQ_BSN_MODULUS, 
					  (mac_hdr_ptr->bsn_start + mac_hdr_ptr->bsn_count - 1) % ARQ_BSN_MODULUS)))
				 {
				 /* This is a duplicate BSN. Do not		*/
				 /* forward the PDU to higher layer and	*/
				 /* destroy it.							*/

#ifndef OPD_NO_DEBUG		
				 /* DEBUG trace.										*/		
				 if (op_prg_odb_ltrace_active ("wimax_arq_bsn"))
					 {
					 char msg1[256];
		
					 sprintf (msg1, "Arriving [%d, %d]   In-list[%d,%d]", 
						 mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count, bsn_ptr->start, bsn_ptr->count);			
					 op_prg_odb_print_minor ("Duplicate:", msg1, OPC_NIL);
					 }
#endif				 
				 FRET (OPC_FALSE);
				 }
			 
			if (wimax_arq_bsn_greather_than (bsn_ptr->start, mac_hdr_ptr->bsn_start))
				{
#ifndef OPD_NO_DEBUG		
				/* DEBUG trace.										*/		
				if (op_prg_odb_ltrace_active ("wimax_arq_bsn"))
					{
					char msg1[256];
		
					sprintf (msg1, "In-list[%d,%d] > Arriving[%d, %d]", 
						bsn_ptr->start, bsn_ptr->count, mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count);			
					op_prg_odb_print_minor (msg1, OPC_NIL);
					}
#endif
						
				if (wimax_arq_bsn_equal (((mac_hdr_ptr->bsn_start + 
					mac_hdr_ptr->bsn_count /*+ 1*/) % ARQ_BSN_MODULUS), bsn_ptr->start))
					{
					if (pos > 0)
						prev_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, pos - 1);
					else
						prev_bsn_ptr = bsn_ptr;
					 
					 if (wimax_arq_bsn_equal (((prev_bsn_ptr->start + prev_bsn_ptr->count /*+ 1*/) 
						 % ARQ_BSN_MODULUS), mac_hdr_ptr->bsn_start))
						 {
						 /* The arriving BSN blocks will*/
						 /* fusion with two existing	*/
						 /* BSN bloscks.				*/	
						 
						 /* All BSN information will be */
						 /* merged into the previous BSN*/
						 /* element.					*/
						 prev_bsn_ptr->count = 	prev_bsn_ptr->count + mac_hdr_ptr->bsn_count + bsn_ptr->count;
						 
						 /* Remove the current element.	*/
						 bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_remove (arq_rx_ptr, pos);
						 wimax_arq_bsn_element_destroy (&bsn_ptr);
						 
						 /* Update the ending SDU 		*/
						 /* sequence number for the 	*/
						 /* BSN element.				*/
						 prev_bsn_ptr->sdu_end = bsn_ptr->sdu_end;

						 }
					 else
						 {
						 /* Arrivng BSN blocks will be 	*/
						 /* fusioned only with the 		*/
						 /* current BSN from the list.	*/	
						 
						 /* Update the initial BSN.		*/
						 bsn_ptr->start = mac_hdr_ptr->bsn_start;
					 
						 /* Update the BSN count.		*/	
						 bsn_ptr->count = 	bsn_ptr->count + mac_hdr_ptr->bsn_count;
						 
						 /* Update the intial SDU 		*/
						 /* sequence number.			*/
						 bsn_ptr->sdu_start = mac_hdr_ptr->sdu_start;
						 }
					 }
				else
					{
					/* Create list element.							*/
					bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_element_create 
						(mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count, arq_rx_ptr);
			
					/* Insert in the list.							*/
					wimax_arq_bsn_list_insert_position (arq_rx_ptr, bsn_ptr, pos);
					}
				FRET (OPC_TRUE);
				}
			else
				{
#ifndef OPD_NO_DEBUG		
				/* DEBUG trace.										*/		
				if (op_prg_odb_ltrace_active ("wimax_arq_bsn"))
					{
					char msg1[256];
		
					sprintf (msg1, "In-list[%d,%d] <= Arriving[%d, %d]", 
						bsn_ptr->start, bsn_ptr->count, mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count);			
					op_prg_odb_print_minor (msg1, OPC_NIL);
					}
#endif				
				if (wimax_arq_bsn_equal (((bsn_ptr->start + 
					bsn_ptr->count) % ARQ_BSN_MODULUS), mac_hdr_ptr->bsn_start))
					{
					if ((pos + 1) < list_size)
						next_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, pos + 1);
					else
						next_bsn_ptr = bsn_ptr;
					 
					if (wimax_arq_bsn_equal (((mac_hdr_ptr->bsn_start + mac_hdr_ptr->bsn_count) 
						 % ARQ_BSN_MODULUS), next_bsn_ptr->start))
						{
						 /* The arriving BSN blocks will*/
						 /* fusion with two existing	*/
						 /* BSN blocks.				*/	
						 
						 /* All BSN information will be */
						 /* merged into the previous BSN*/
						 /* element.					*/
						 bsn_ptr->count = 	bsn_ptr->count + mac_hdr_ptr->bsn_count + next_bsn_ptr->count;
						 
						 /* Remove the current element.	*/
						 next_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_remove (arq_rx_ptr, pos + 1);
 						 wimax_arq_bsn_element_destroy (&next_bsn_ptr);
						 
						 /* Update the ending sequence	*/
						 /* number.						*/
						 bsn_ptr->sdu_end = next_bsn_ptr->sdu_end;
						 }
					 else
						 {
						 /* Arrivng BSN blocks will be 	*/
						 /* fusioned only with the 		*/
						 /* current BSN from the list.	*/	
						 bsn_ptr->count = 	bsn_ptr->count + mac_hdr_ptr->bsn_count;
						 
						 /* Update the ending sequence	*/
						 /* number.						*/
						 bsn_ptr->sdu_end = mac_hdr_ptr->sdu_end;
						 }	
					 FRET (OPC_TRUE);					 
					 }
				else if ((pos + 1 == list_size) && 
					wimax_arq_bsn_greather_than (mac_hdr_ptr->bsn_start, ((bsn_ptr->start + 
					bsn_ptr->count) % ARQ_BSN_MODULUS)))
					{
					/* If this is the last element in 	*/
					/* BSN list, add the arriving BSN	*/
					/* at the end of the list.			*/
					/* Create list element.							*/
					bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_element_create 
						(mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count, arq_rx_ptr);
			
					/* Associate the SDU sequence information to	*/
					/* this BSN element.							*/
					wimax_arq_bsn_element_sdu_info_add (mac_hdr_ptr->sdu_start, mac_hdr_ptr->sdu_end, bsn_ptr);		
					
					/* Insert in the list.							*/
					wimax_arq_bsn_list_insert_position (arq_rx_ptr, bsn_ptr, (int) OPC_LISTPOS_TAIL);
					
					 FRET (OPC_TRUE);					 
					}				
				}
			}
		 }
	FRET (OPC_FALSE);
	}
	
static void
wimax_arq_bsn_list_print (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	WimaxT_Arq_Conn_Parameters* 	arq_params_ptr;
	WimaxT_Arq_Bsn_List_Element*	bsn_ptr;
	int								list_size, pos;	
	
	/** Inserts the indicated BSN numbers into a list	**/
	/** of BSNs waiting to be acknowledged.				**/ 
	FIN (wimax_arq_bsn_list_print ());
	
	/* Access the ARQ RX module.						*/
	arq_params_ptr 	= arq_rx_ptr->arq_params_ptr;	
	
	printf ("BSN List\n===========================\n");
		
	/* Check if the list already exists.				*/
	if ((list_size = wimax_arq_bsn_list_size (arq_rx_ptr)) == 0)
		{
		printf ("    ****   EMPTY   ****\n");		
		FOUT;
		}
	 else	
		 {
		 for (pos = 0; pos < list_size; pos++)
			 {
			 bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, pos);

			 if (bsn_ptr != OPC_NIL)
				 {
				 printf ("(%d) Start[%d] Count[%d] End[%d] Purge_Time[%f] SDU.start[%d.%d] SDU.end[%d.%d]\n", 
					 pos, bsn_ptr->start, bsn_ptr->count, bsn_ptr->start + bsn_ptr->count - 1, 
					 op_ev_valid (bsn_ptr->purge_evhdl) ? op_ev_time (bsn_ptr->purge_evhdl) : -1.0,
					 bsn_ptr->sdu_start.range_count, bsn_ptr->sdu_start.count,
					 bsn_ptr->sdu_end.range_count, bsn_ptr->sdu_end.count);
				 }
			 }
		 }
	printf ("===========================\n\n");	 
	FOUT;
	}
	
static int
wimax_arq_bsn_list_continuity_check (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, WimaxT_Mac_Header_Fields* mac_hdr_ptr)
	{
	int 							total_bsn_count = 0;
	WimaxT_Arq_Bsn_List_Element*	first_bsn_ptr;
	
	/** This function checks if the first BSN stored in the	**/
	/** BSNs' pending list is contiguous (next int value) 	**/
	/** with the last BSN indicated in the MAC header.		**/	
	/** In case the first BSN in the list is contiguous, 	**/
	/** then this function computes the total number of 	**/
	/** blocks that the window start should move: arriving	**/
	/** BSN count + count of all contiguous BSNs in the 	**/
	/** pending list.										**/
	FIN (wimax_arq_bsn_list_continuity_check ());

	/* Access the first BSN element within the list.		*/
	first_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, 0);

#ifndef OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("wimax_arq_bsn"))
		{
		char str[256];
		
		sprintf (str, "Arriving BSN_start[%d] count[%d]; First element BSN_start[%d] count[%d]", 
			mac_hdr_ptr->bsn_start, mac_hdr_ptr->bsn_count, first_bsn_ptr->start, first_bsn_ptr->count);
			
		op_prg_odb_print_minor ("Continuity check:", str, OPC_NIL);	
		}
#endif

	/* Check if the arriving BSNs are continuous with the 	*/
	/* first element in the list.							*/	
	if (((mac_hdr_ptr->bsn_start + mac_hdr_ptr->bsn_count) % ARQ_BSN_MODULUS) == first_bsn_ptr->start)
		{
		/* Compute the total number of continuos BSNs.		*/	 
		total_bsn_count = first_bsn_ptr->count + mac_hdr_ptr->bsn_count;
		
		/* Remove the first element in the list and 		*/
		/* deallocate its memory.							*/	
		first_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_remove (arq_rx_ptr, 0);
		wimax_arq_bsn_element_destroy (&first_bsn_ptr);
		}
	else
		{
		/* The BSN count should be equal to the arriving	*/
		/* BSN count.										*/
		total_bsn_count = mac_hdr_ptr->bsn_count;
		}
	
	FRET (total_bsn_count);
	}

void
wimax_arq_discard_msg_processing (Packet* arq_discard_pkptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	int								cid;
	int								bsn_to_discard;
	WimaxT_Arq_Rx_Module_Data* 		arq_rx_ptr;	
	WimaxT_Receiver_Conn_Element*	rx_conn_elem_ptr;
	WimaxT_Arq_Bsn_List_Element *	first_bsn_ptr;
	int								bsn_elem_count;
		
	/** This function builds a PDU extracting SDU blocks	**/
	/** the DATA Q. The MAC PDU payload and subheaders are	**/
	/** determined by the size of the grant and the SDUs in **/
	/** the DATA Q.											**/
	/** Fragmentation and packing are perfomed as needed 	**/
	/** based on the grant size.							**/
	FIN (wimax_arq_discard_msg_processing ());

	op_pk_nfd_get_int32 (arq_discard_pkptr, "CID", &cid);

	/* Use the CID as a key into a hash of receiver elements*/
	/* in order to find the corresponding connection. 		*/
	rx_conn_elem_ptr = (WimaxT_Receiver_Conn_Element *) wimax_sup_demux_conn_get(data_plane_info_ptr->demux_ptr, cid); 
	
	/* Verify that the RX module is valid.					*/
	if (rx_conn_elem_ptr == OPC_NIL) 
		op_sim_end ("ARQ cannot locate the connection for the arriving Discard Message", "","","");

	/* Get the ARQ RX module.								*/
	arq_rx_ptr = rx_conn_elem_ptr->arq_rx_module_data_ptr;
	
	/* Read the BSN to be discarded.						*/
	op_pk_nfd_get_int32 (arq_discard_pkptr, "BSN", &bsn_to_discard);
	
#ifndef OPD_NO_DEBUG
	/* Debug trace .										*/
	if (op_prg_odb_ltrace_active ("wimax_arq_disc"))
		{
		char	msg [256]; 

		sprintf (msg, "Discard_BSN [%d] RX WND START [%d]  CID[%d]", 
			bsn_to_discard, arq_rx_ptr->wnd_start, rx_conn_elem_ptr->service_flow_ptr->cid);
		op_prg_odb_print_major ("-----ARQ Discard received ----", msg, OPC_NIL); 
		}
#endif
	
	/* Check if the BSN indicated by the discard message	*/
	/* is within the ARQ RX window.							*/
	if (!wimax_arq_bsn_greather_than (bsn_to_discard, arq_rx_ptr->wnd_start) && (bsn_to_discard != arq_rx_ptr->wnd_start))
		{
		/* The ARQ message is no longer needed.					*/
		op_pk_destroy (arq_discard_pkptr);
		
		/* Old BSN, ignore the Discard message.				*/
		FOUT;
		}
	
	
	/* Check if there are received BSNs that are pending of	*/
	/* being acknowledged.									*/
	bsn_elem_count = wimax_arq_bsn_list_size (arq_rx_ptr);	
	
	if (bsn_elem_count > 0)
		{
		/* Loop through the received BSN blocks.			*/
		while (bsn_elem_count > 0)
			{
			/* Access the first BSN element within the list.*/
			first_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_access (arq_rx_ptr, 0);
		
#ifndef OPD_NO_DEBUG
			/* Debug trace .								*/
			if (op_prg_odb_ltrace_active ("wimax_arq_disc"))
				{
				char	msg [256]; 

				sprintf (msg, "BSN_ELEM: bsn_start [%d]  bsn_count[%d]  bsn_end[%d]", first_bsn_ptr->start,
					first_bsn_ptr->count, (first_bsn_ptr->start + first_bsn_ptr->count - 1) % ARQ_BSN_MODULUS);
				op_prg_odb_print_minor (msg, OPC_NIL); 
				}
#endif
			
			/* Case 1: The first BSN in the list is larger than	*/
			/* the BSN indicated in the ARQ discard message.	*/	
			if (wimax_arq_bsn_greather_than (first_bsn_ptr->start, (bsn_to_discard + 1) % ARQ_BSN_MODULUS))
				{
				/* Update the ARQ RX window start based only in	*/
				/* the discard message value.					*/
				arq_rx_ptr->wnd_start = (bsn_to_discard + 1) % ARQ_BSN_MODULUS;
			
				/* Use the SDU sequence information included	*/
				/* in this discard message, to update the ARQ RX*/
				/* SDU sequence counter. The next expected SDU 	*/
				/* sequence number is one after the SDU indicated*/
				/* in this discard message.						*/
				wimax_arq_rx_sdu_sequence_update_from_frame (arq_discard_pkptr, arq_rx_ptr);
			
				/* Exit the loop.								*/
				break;
				}
			else if (((wimax_arq_bsn_greather_than (((first_bsn_ptr->start + first_bsn_ptr->count - 1) % ARQ_BSN_MODULUS), bsn_to_discard) ||
					wimax_arq_bsn_equal (((first_bsn_ptr->start + first_bsn_ptr->count - 1) % ARQ_BSN_MODULUS), bsn_to_discard)) &&
					(wimax_arq_bsn_greather_than (bsn_to_discard, first_bsn_ptr->start) ||
					wimax_arq_bsn_equal (bsn_to_discard, first_bsn_ptr->start))) ||
					wimax_arq_bsn_equal (first_bsn_ptr->start, (bsn_to_discard + 1) % ARQ_BSN_MODULUS))
				{
				/* Case 2: the BSN idicated in the discard 		*/
				/* message overlaps (or it is contigous with 	*/
				/* the current BSN element in the list.			*/
				/* Eliminate the BSN element and move the 		*/
				/* window start after it.						*/
				
				/* There are contiguous BSNs in the pending list*/
				/* The window start moves after the pending BSNs*/
				arq_rx_ptr->wnd_start = (first_bsn_ptr->start + first_bsn_ptr->count) % ARQ_BSN_MODULUS;	
			
				/* Check if in sequence delivery is enabled on	*/
				/* this connection.								*/
				if (arq_rx_ptr->arq_params_ptr != OPC_NIL &&
					arq_rx_ptr->arq_params_ptr->in_sequence_delivery_enabled == OPC_TRUE)
					{
#ifndef OPD_NO_DEBUG				
					if (op_prg_odb_ltrace_active ("wimax_arq_seq_disc"))
						{
						char msg1[256];
					
						sprintf (msg1, "---ARQ RX [next SDU]: SDU sequence count[%d] range[%d] PKID[" SIMC_PK_ID_FMT "]", 
							arq_rx_ptr->next_sdu.count, arq_rx_ptr->next_sdu.range_count,
							op_pk_id (arq_discard_pkptr));
						op_prg_odb_print_major (msg1, OPC_NIL);
						}					
#endif				
	
					/* The expected SDU is now one after the 		*/
					/* SDU sequence number specified in the BSN 	*/
					/* element about to be dropped.					*/
				
					/* Increase the SDU count in the BSN element.	*/
					wimax_arq_sdu_number_increase (&(first_bsn_ptr->sdu_end), 1);
				
					/* Update the ARQ RX SDU sequence counter.		*/
					arq_rx_ptr->next_sdu = 	first_bsn_ptr->sdu_end; 

#ifndef OPD_NO_DEBUG				
					if (op_prg_odb_ltrace_active ("wimax_arq_seq_disc") )
						{
						char msg1[256];
						sprintf (msg1, "---Updated ARQ RX [next SDU]: SDU sequence count[%d] range[%d]", 
							arq_rx_ptr->next_sdu.count, arq_rx_ptr->next_sdu.range_count);
						op_prg_odb_print_major (msg1, OPC_NIL);
						}							
#endif				
					}
			
				/* Remove the first element in the list and 	*/
				/* deallocate its memory.						*/	
				first_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_remove (arq_rx_ptr, 0);
				wimax_arq_bsn_element_destroy (&first_bsn_ptr);
			
				/* Exit the loop.								*/
				break;
				}
			else
				{
				/* The BSN to discard goes beyond the BSNs in 	*/
				/* the received list.							*/

				/* Remove the first element in the list and 	*/
				/* deallocate its memory.						*/	
				first_bsn_ptr = (WimaxT_Arq_Bsn_List_Element *) wimax_arq_bsn_list_remove (arq_rx_ptr, 0);
				wimax_arq_bsn_element_destroy (&first_bsn_ptr);
			
				/* Update the BSN element count.				*/	
				bsn_elem_count = wimax_arq_bsn_list_size (arq_rx_ptr);
			
				/* If there are no more elements...				*/
				if (bsn_elem_count == 0)
					{
					/* Update the ARQ RX window start based only in	*/
					/* the discard message value.					*/
					arq_rx_ptr->wnd_start = (bsn_to_discard + 1) % ARQ_BSN_MODULUS;
					
					/* Use the SDU sequence information included	*/
					/* in this discard message, to update the ARQ RX*/
					/* SDU sequence counter. The next expected SDU 	*/
					/* sequence number is one after the SDU indicated*/
					/* in this discard message.						*/
					wimax_arq_rx_sdu_sequence_update_from_frame (arq_discard_pkptr, arq_rx_ptr);
					}
				}
			}
		}
	else
		{
		/* Update the ARQ RX window start.					*/
		arq_rx_ptr->wnd_start = (bsn_to_discard + 1) % ARQ_BSN_MODULUS;
		
		/* Use the SDU sequence information included	*/
		/* in this discard message, to update the ARQ RX*/
		/* SDU sequence counter. The next expected SDU 	*/
		/* sequence number is one after the SDU indicated*/
		/* in this discard message.						*/
		wimax_arq_rx_sdu_sequence_update_from_frame (arq_discard_pkptr, arq_rx_ptr);
		}

#ifndef OPD_NO_DEBUG
	/* Debug trace .										*/
	if (op_prg_odb_ltrace_active ("wimax_arq_disc"))
		{
		char	msg [256]; 

		sprintf (msg, "New RX WND START [%d]", arq_rx_ptr->wnd_start);
		op_prg_odb_print_minor (msg, OPC_NIL); 
		}
#endif
	
	/* Schedule the ACK message to notify the window update	*/
 	/* due to reception of the discard message.				*/
	wimax_arq_ack_timer_schedule (rx_conn_elem_ptr->arq_rx_module_data_ptr);
	
	/* The ARQ message is no longer needed.					*/
	op_pk_destroy (arq_discard_pkptr);
	
	FOUT;
	}

void
wimax_arq_rx_sdu_sequence_update_from_frame (Packet* pkptr, WimaxT_Arq_Rx_Module_Data* arq_rx_ptr)
	{
	WimaxT_Arq_Sdu_Number* notify_sdu_number_ptr;
		
	/** Uses the SDU sequence information store in the discard frame	**/
	/** to update the ARQ RX SDU sequence counter.						**/
	FIN (wimax_arq_rx_sdu_sequence_update_from_frame());

	/* Check if in sequence delivery is enabled on	*/
	/* this connection.								*/
	if (arq_rx_ptr->arq_params_ptr != OPC_NIL && 
		arq_rx_ptr->arq_params_ptr->in_sequence_delivery_enabled == OPC_FALSE)
		FOUT;
	
	/*	Remove the SDU sequence information from*/
	/* the management frame.					*/ 
	notify_sdu_number_ptr = (WimaxT_Arq_Sdu_Number *) wimax_arq_sdu_sequence_remove (pkptr);

#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_arq_seq_disc"))
		{
		char msg1[256];
		
		sprintf (msg1, "ARQ RX [next SDU]: SDU sequence count[%d] range[%d] PKID[" SIMC_PK_ID_FMT "]", 
			arq_rx_ptr->next_sdu.count, arq_rx_ptr->next_sdu.range_count,
			op_pk_id (pkptr));
		op_prg_odb_print_major (msg1, OPC_NIL);
		}					
#endif	
	
	/* Update using the SDU sequence counter extracted from the discard message.	*/
	wimax_arq_sdu_sequence_update_from_notification (&(arq_rx_ptr->next_sdu), &notify_sdu_number_ptr);

#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_arq_seq_disc") || op_prg_odb_ltrace_active ("wimax_arq_seq_only"))
		{
		char msg1[256];
		sprintf (msg1, "Updated ARQ RX [next SDU]: SDU sequence count[%d] range[%d]", 
			arq_rx_ptr->next_sdu.count, arq_rx_ptr->next_sdu.range_count);
		op_prg_odb_print_major (msg1, OPC_NIL);
		}			
#endif	
	
	FOUT;
	}
	
void
wimax_arq_sdu_sequence_update_from_notification (WimaxT_Arq_Sdu_Number* current_sdu_sequence_ptr, WimaxT_Arq_Sdu_Number** notify_sdu_sequence_pptr)
	{
	/** Increments the notified SDU sequence number by 1 and 	**/
	/** assigns its value to the current SDU sequence counter.	**/
	FIN (wimax_arq_sdu_sequence_update_from_notification());

	/* Update the rx SDU count. 						*/
	if (wimax_arq_sdu_number_larger_than ((*notify_sdu_sequence_pptr), current_sdu_sequence_ptr))
		{
		/* The expected SDU is now one after the 		*/
		/* SDU sequence number specified in the BSN 	*/
		/* element about to be dropped.					*/
		wimax_arq_sdu_number_increase (*notify_sdu_sequence_pptr, 1);
		(*current_sdu_sequence_ptr) = 	(**notify_sdu_sequence_pptr); 
		}
	
	/* Free the memory for the notification.			*/
	op_prg_mem_free (*notify_sdu_sequence_pptr);
	
	FOUT;
	}

static void
wimax_arq_tx_wnd_start_update (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr, int block_count)
	{
	/** Increases the ARQ TX window start by block_count**/
	/**  and stores the time when this update occurs.	**/	
	FIN (wimax_arq_tx_wnd_start_update ());

	/* Increase the ARQ TX window start.				*/
	wimax_arq_bsn_increment (&(arq_tx_ptr->wnd_start), block_count);
	
	/* ARQ TX SYNC LOSS timer operation.				*/
	/* Store the current window update time.			*/	 
	arq_tx_ptr->last_wnd_update_time = op_sim_time ();
	
	/* The window update operation is now more recent 	*/
	/* than the last SDU arriving time. Reset the value	*/
	/* of the SDU arrival time.							*/
	/* This is used to detect if the window_start stops	*/
	/* moving for certain time (SYNC LOSS interval).	*/
	arq_tx_ptr->last_rcvd_sdu_time = WIMAXC_TIME_INVALID;
	
	FOUT;
	}

void
wimax_arq_sync_loss_timer_schedule (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	/** Schedules (if needed) a sync loss timer event 		**/
	/** for the indicated ARQ TX module.					**/
	FIN (wimax_arq_sync_loss_timer_schedule ());
	
#ifndef OPD_NO_DEBUG
	/* DEBUG trace. 										*/
	if (op_prg_odb_ltrace_active ("wimax_arq_sync"))
		{
		char msg1[256];
	
		sprintf (msg1, "Evaluate SYNC LOSS Timer. CID[%d], Source[%s], Dest[%s], Sync Interval[%f], last time[%f]", 
			arq_tx_ptr->service_flow_ptr->cid, arq_tx_ptr->service_flow_ptr->src_node_name_ptr,
			arq_tx_ptr->service_flow_ptr->dest_node_name_ptr,
			arq_tx_ptr->arq_params_ptr->sync_loss_interval_sec,
			arq_tx_ptr->last_rcvd_sdu_time );			
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
#endif
	
	/* A sync loss interval with zero value is consider		*/
	/* infinite. Then no sync loss timer event should be	*/
	/* scheduled.											*/
	if (arq_tx_ptr->arq_params_ptr->sync_loss_interval_sec == 0)
		{
		/* The SYNC LOSS INTERVAL is set to zero. This		*/
		/* is considered as disabled. Standard specifies 	*/
		/* that with a zero value this timer becomes 		*/
		/* infinite.										*/
		FOUT;
		}
		
	/* Check if the timer is already running.				*/		
	if (!wimax_arq_sync_loss_timer_is_active (arq_tx_ptr))
		{
		/* Schedule the sync loss timer.					*/
		wimax_arq_sync_loss_timer_set (arq_tx_ptr);

#ifndef OPD_NO_DEBUG
		/* DEBUG trace. 									*/
		if (op_prg_odb_ltrace_active ("wimax_arq_sync"))
			{
			char msg1[256];
	
			sprintf (msg1, "Starting SYNC LOSS Timer. CID[%d], Source[%s], Dest[%s]", 
				arq_tx_ptr->service_flow_ptr->cid, arq_tx_ptr->service_flow_ptr->src_node_name_ptr,
				arq_tx_ptr->service_flow_ptr->dest_node_name_ptr);			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
#endif
		
		}
	else if (arq_tx_ptr->last_rcvd_sdu_time == WIMAXC_TIME_INVALID)
		{
		/* If the timer was already running, keep the last 	*/
		/* time this fuction was called.					*/
		arq_tx_ptr->last_rcvd_sdu_time = op_sim_time ();
		}
		
	FOUT;
	}

static Boolean
wimax_arq_sync_loss_timer_is_active (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	Boolean active;
		
	/** Evaluates if the sync loss timer for the indicated	**/
	/** ARQ TX module is active or not.						**/
	FIN (wimax_arq_sync_loss_timer_is_active ());
	
	/* Ge the status of the event handler.					*/
	active = op_ev_valid (arq_tx_ptr->sync_loss_evhdl);
	
	/* Return the status of the event handler.				*/
	FRET (active);
	}

static void
wimax_arq_sync_loss_timer_set (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr)
	{
	double		next_sync_loss_time;
	double		current_time;
	
	/** Schedules the sync loss timer event.				**/
	FIN (wimax_arq_sync_loss_timer_set ());
	
	/* Ge the current simulation time.						*/
	current_time = op_sim_time ();

	/* Reset the memory of the last window update time.		*/
	arq_tx_ptr->last_wnd_update_time = WIMAXC_TIME_INVALID;

	/* Set the time that corresponds to the latest received	*/
	/* SDU time (current time).								*/
	arq_tx_ptr->last_rcvd_sdu_time = op_sim_time ();
		
	/* Compute the time when the sync loss timer will 		*/
	/* expire.												*/
	next_sync_loss_time = current_time + arq_tx_ptr->arq_params_ptr->sync_loss_interval_sec;

#ifndef OPD_NO_DEBUG
		/* DEBUG trace.										*/
		if (op_prg_odb_ltrace_active ("wimax_arq_sync"))
			{
			char msg1[256];
	
			sprintf (msg1, "Schedule COMPLETE SYNC LOSS timer. time[%f]", next_sync_loss_time);			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
#endif

	/* Schedule the sync loss timer event. The event handler*/
	/* kept by the ARQ TX module.							*/
	arq_tx_ptr->sync_loss_evhdl = op_intrpt_schedule_call 
		(next_sync_loss_time, 0, wimax_arq_sync_loss_timer_call, arq_tx_ptr);

	FOUT;
	}
	
static void
wimax_arq_sync_loss_timer_call (void* arq_tx_vptr, int PRG_ARG_UNUSED (code))
	{
	WimaxT_Arq_Tx_Module_Data* 	arq_tx_ptr = (WimaxT_Arq_Tx_Module_Data *) arq_tx_vptr;
	double 						next_sync_loss_time;
		
	/** This function is called when the sync loss timer event	**/
	/** expires.												**/
	FIN (wimax_arq_sync_loss_timer_call ());	

#ifndef OPD_NO_DEBUG	
	/* DEBUG trace.								*/	
	if (op_prg_odb_ltrace_active ("wimax_arq_sync"))
		{
		char msg1[256];

		sprintf (msg1, "SYNC LOSS Timer Expires. CID[%d], Source[%s], Dest[%s]", 
				arq_tx_ptr->service_flow_ptr->cid, arq_tx_ptr->service_flow_ptr->src_node_name_ptr,
				arq_tx_ptr->service_flow_ptr->dest_node_name_ptr);				
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
#endif	
	
	/* Check if the last window update time has been updated.	*/
	if (arq_tx_ptr->last_wnd_update_time == WIMAXC_TIME_INVALID)
		{
		/* The WIMAX_TIME_INVALID value was assigned when this	*/
		/* sync loss timer (the one expiring now), was 			*/
		/* scheduled. If the value has not change since then, it*/
		/* means that the ARQ TX window start was never updated	*/
		/* (it has not moved) for the entire duration of the 	*/
		/* sync loss timer. This triggers the reset procedure.	*/	
		
		/* Lock all data transmissions within this ARQ TX		*/
		/* module.												*/
		arq_tx_ptr->sync_loss_lock_enabled = OPC_TRUE;
	
#ifndef OPD_NO_DEBUG		
		/* DEBUG trace.											*/ 
		if (op_prg_odb_ltrace_active ("wimax_arq_sync"))
			{
			char msg1[256];
	
			sprintf (msg1, "ARQ RX Window had no movement: Start RESET procedure.");			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}	
#endif		
		wimax_arq_tx_sync_loss_timer_stat_update (arq_tx_ptr);

		/* Send a RESET message type 0x0 to the ARQ RX module.	*/
		wimax_arq_reset_send (0, arq_tx_ptr->service_flow_ptr->cid, arq_tx_ptr->service_flow_ptr->dest_mac_objid);
		}
	else if (arq_tx_ptr->last_rcvd_sdu_time == WIMAXC_TIME_INVALID)
		{
		/* Reset the last window update time.					*/
		arq_tx_ptr->last_wnd_update_time = WIMAXC_TIME_INVALID;
		
#ifndef OPD_NO_DEBUG	
		/* DEBUG trace.											*/
		if (op_prg_odb_ltrace_active ("wimax_arq_sync"))
			{
			char msg1[256];
			
			sprintf (msg1, "ARQ RX Window is moving: Do NOT reset.");			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}		
#endif		
		}
	else
		{
		/* Reset the last window update time.					*/		
		arq_tx_ptr->last_wnd_update_time = WIMAXC_TIME_INVALID;
		
		/* Compute the next expiration of the SYNC LOSS timer	*/
		/* using the last PDU arrival time. 					*/
		next_sync_loss_time = arq_tx_ptr->last_rcvd_sdu_time + arq_tx_ptr->arq_params_ptr->sync_loss_interval_sec;
			
		/* Make sure the expiration time occurs after the 		*/
		/* current time.										*/
		if (next_sync_loss_time < op_sim_time ())
			{
			/* Override using the current time.					*/
			next_sync_loss_time = op_sim_time ();
			}
		
		/* Schedule the next expiration of the SYNC LOSS timer.	*/	
		arq_tx_ptr->sync_loss_evhdl = op_intrpt_schedule_call 
			(next_sync_loss_time, 0, wimax_arq_sync_loss_timer_call, arq_tx_ptr);
		
#ifndef OPD_NO_DEBUG		
		/* DEBUG trace.											*/	
		if (op_prg_odb_ltrace_active ("wimax_arq_sync"))
			{
			char msg1[256];
	
			sprintf (msg1, "Schedule PARTIAL SYNC LOSS timer. time[%f], last sdu time[%f]", 
				next_sync_loss_time, arq_tx_ptr->last_rcvd_sdu_time);			
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
#endif		
		}
	FOUT;
	}

static void
wimax_arq_reset_send (int reset_type, int cid, Objid arq_objid)
	{
	Packet* reset_pkptr;
	
	/** Creates and send an ARQ RESET message.		**/ 
	FIN (wimax_arq_reset_send ());
	
	/* Create the packet.							*/
	reset_pkptr = op_pk_create_fmt ("wimax_mgmt_arq_reset");
	
	/* Set the fields.								*/
	op_pk_nfd_set_int32 (reset_pkptr, "CID", cid);
	op_pk_nfd_set_int32 (reset_pkptr, "Packet Role", WIMAX_CONTROL_PACKET);
	op_pk_nfd_set_int32 (reset_pkptr, "Management Message Type", WimaxC_Mac_Mgmt_Arq_Reset);
	op_pk_nfd_set_int32 (reset_pkptr, "Type", reset_type);	
	op_pk_nfd_set_int32 (reset_pkptr, "Header Type", WIMAX_HT_GENERIC);
	
	/* Send the RESET message.						*/
	op_pk_deliver (reset_pkptr, arq_objid, WIMAX_MAX_FROM_PHY_LAYER);
	
	FOUT;
	}

void
wimax_arq_reset_msg_processing (Packet* reset_pkptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	int								cid;
	int								reset_type;
	WimaxT_Shaper_Queue_Elem* 		sq_elem_ptr;	
	WimaxT_Receiver_Conn_Element* 	rx_conn_elem_ptr;	

	/** Process an arriving ARQ reset message.					**/
	FIN (wimax_arq_reset_msg_processing ());

	/* Get the CID for which this reset message corresponds.	*/
	op_pk_nfd_get_int32 (reset_pkptr, "CID", &cid);

	/* Get the reset message type.								*/
	op_pk_nfd_get_int32 (reset_pkptr, "Type", &reset_type);

	/* The ARQ message is no longer needed.						*/
	op_pk_destroy (reset_pkptr);
	
	/* Only ARQ RESET originated by the ARQ TX module is 		*/
	/* supported. Then if reset type is 0x0 means that this		*/
	/* is the ARQ RX. Otherwise this module is an ARQ TX 		*/
	/* receiving the reset response (type 0x1) from the ARQ RX.	*/
	
	/* If the reset message is type 0x0.						*/
	if (reset_type == 0)
		{
		/* Use the CID as a key into a hash of receiver elements*/
		/* in order to find the corresponding connection. 		*/
		rx_conn_elem_ptr = (WimaxT_Receiver_Conn_Element *) wimax_sup_demux_conn_get(data_plane_info_ptr->demux_ptr, cid); 	
		
		/* Veify that the RX module is valid.					*/
		if (rx_conn_elem_ptr == OPC_NIL) 
			op_sim_end ("ARQ cannot locate the connection for the arriving Reset Message", "","","");

		/* Reset all values within the ARQ RX module.			*/
		wimax_arq_rx_module_wnd_reset (rx_conn_elem_ptr->arq_rx_module_data_ptr);

		/* Send a RESET message type 0x1 to the ARQ TX module.	*/
		wimax_arq_reset_send (1, cid, rx_conn_elem_ptr->service_flow_ptr->src_mac_objid);

#ifndef OPD_NO_DEBUG		
		/* Debug trace .										*/
		if (op_prg_odb_ltrace_active ("wimax_arq_reset"))
			{
			char	msg [256]; 

			sprintf (msg, "ARQ RX: Received RESET 0x0. CID[%d]", 
				rx_conn_elem_ptr->service_flow_ptr->cid);
			op_prg_odb_print_major (msg, OPC_NIL); 
			}
#endif		
		}
	else
		{
		/* Use the CID as a key into a hash of shaper-queue 	*/
		/* elements  in order to find the shaper-queue for the	*/
		/* CID connection. 										*/
		sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_info_ptr->mux_ptr, cid); 

		/* Check that the TX module is valid.					*/
		if (sq_elem_ptr == OPC_NIL) 
			op_sim_end ("ARQ cannot locate the connection for the arriving ACK", "","","");

		/* Reset the ARQ TX module. This opertation also unlocks the*/
		/* ARQ transmissions.										*/
		wimax_arq_tx_module_wnd_reset (sq_elem_ptr->arq_tx_module_data_ptr);
		wimax_sup_seg_buffer_flush (sq_elem_ptr->queue_ptr->seg_buffer_ptr);

#ifndef OPD_NO_DEBUG		
		/* Debug trace .										*/
		if (op_prg_odb_ltrace_active ("wimax_arq_reset"))
			{
			char	msg [256]; 

			/* Create a string that contains the buffer size in packets and bytes.	*/
			sprintf (msg, "ARQ RX: Received RESET 0x1. CID[%d]", 
				sq_elem_ptr->service_flow_ptr->cid);
			op_prg_odb_print_major (msg, OPC_NIL); 
			}
#endif		
		/* If there are SDUs in the TX data Q, re-schedule the 		*/
		/* SYNC LOSS timer.											*/
		if (!oms_buffer_is_empty (sq_elem_ptr->queue_ptr->buffer))
			{
			/* Re-start the SYNC LOSS timer.						*/	
			wimax_arq_sync_loss_timer_schedule (sq_elem_ptr->arq_tx_module_data_ptr);
			}
		}
	FOUT;
	}

int
wimax_arq_block_size_bits_from_service_flow_get (WimaxT_Service_Flow* service_flow_ptr)
	{
	/** This function returns the ARQ block size in bits configured 	**/
	/** for the specified service flow. If the service flow does not 	**/
	/** support ARQ then the value returned is 0 (zero).				**/
	FIN (wimax_arq_block_size_from_service_flow_get ());
		
	/* Verify that the connection/flow supports ARQ.					*/	
	if ((service_flow_ptr == OPC_NIL) || (!wimax_sup_conn_arq_enabled(service_flow_ptr)))
		FRET (0); /* Invalid service flow or ARQ not enabled.			*/

	/* Return the ARQ block size.										*/
	FRET (service_flow_ptr->arq_params_ptr->block_size * 8);
	}
