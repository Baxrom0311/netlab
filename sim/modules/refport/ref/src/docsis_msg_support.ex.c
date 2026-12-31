/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/docsis/docsis_msg_support.ex.c (26692 bytes, 808 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for docsis_cmts.
 */
/* docsis_msg_support.ex.c 				*/
/* DOCSIS support package to create, 	*/
/* process and destroy DOCSIS messages.	*/

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/***** Include *****/
#include <opnet.h>
#include <docsis.h>
#include <docsis_constants.h>
#include <docsis_frame.h>
#include <docsis_qos.h>
#include <docsis_msg_support.h>
#include <docsis_support.h>


DocsisT_MAC_Header*
docsis_msg_mac_hdr_alloc (void)
	{
	DocsisT_MAC_Header*			mac_hdr_ptr;
	static int					mac_hdr_defined = OPC_FALSE;
	static Pmohandle			mac_hdr_pmh;

	/** Allocate memory for MAC header structure 	**/
	/** and initialize its fields.					**/
	FIN (docsis_mac_hdr_alloc ());

	/* Use pooled memory to allocate memory for DS. 	*/
	if (mac_hdr_defined == OPC_FALSE)
		{
		/* Define pool memory.	*/
		mac_hdr_pmh = op_prg_pmo_define ("Docsis Mac Header", sizeof (DocsisT_MAC_Header), 100);

		/* Prevent redundant definition. */
		mac_hdr_defined = OPC_TRUE;
		}
	
	/* Allocate memory for structure */
	mac_hdr_ptr = (DocsisT_MAC_Header*) op_prg_pmo_alloc (mac_hdr_pmh);

	/* Initialize values in structure */
	mac_hdr_ptr->fc_param 		= DocsisC_Frame_Cntrl_Parm_Unset;
	mac_hdr_ptr->mac_parm 		= DocsisC_Param_Undef;
	mac_hdr_ptr->len_sid		= DocsisC_Param_Undef;
	mac_hdr_ptr->ehdr_tlv_array = DocsisC_Frame_EHDR_Unset;

	FRET (mac_hdr_ptr);
	}


DocsisT_MAC_Header*
docsis_msg_mac_hdr_create (DocsisT_Frame_Cntrl_Parm fc_param, int mac_param, int len_sid, DocsisT_TLV_Array* ehdr_tlv_array)
	{
	DocsisT_MAC_Header*				mac_hdr;

	/** Creates MAC header.	**/
	FIN (docsis_msg_mac_hdr_create (fc_param, mac_param, len_sid, ehdr_tlv_array));

	/* Allocate memory for the MAC header.	*/
	mac_hdr = docsis_msg_mac_hdr_alloc ();

	/* Set the fields of the MAC header.	*/
	mac_hdr->fc_param 		= fc_param;
	mac_hdr->mac_parm 		= mac_param;
	mac_hdr->len_sid 		= len_sid;
	mac_hdr->ehdr_tlv_array = ehdr_tlv_array;

	FRET (mac_hdr);
	}


DocsisT_MAC_Header*
docsis_msg_mac_hdr_copy (DocsisT_MAC_Header* mac_hdr_ptr)
	{
	DocsisT_MAC_Header*			copy_of_mac_hdr_ptr;

	/** Allocate memory for MAC header and copy its contents. **/
	FIN (docsis_msg_mac_hdr_copy (mac_hdr_ptr));

	/* Allocate memory from the pool.	*/
	copy_of_mac_hdr_ptr = docsis_msg_mac_hdr_alloc ();
	
	/* Copy contents of fields */
	op_prg_mem_copy (mac_hdr_ptr, copy_of_mac_hdr_ptr, sizeof (DocsisT_MAC_Header));

	/* Copy the extended header.	*/
	if (mac_hdr_ptr->ehdr_tlv_array != OPC_NIL)
		{
		docsis_msg_ehdr_copy (mac_hdr_ptr->ehdr_tlv_array, copy_of_mac_hdr_ptr->ehdr_tlv_array);
		}
	else
		{
		copy_of_mac_hdr_ptr->ehdr_tlv_array = OPC_NIL;
		}

	FRET (copy_of_mac_hdr_ptr);
	}


void
docsis_msg_ehdr_copy (DocsisT_TLV_Array* from_ehdr_ptr, DocsisT_TLV_Array* to_ehdr_ptr)
	{
	int					i, j;

	FIN (docsis_msg_ehdr_copy (from_ehdr_ptr, to_ehdr_ptr));

	/* Allocate memory for EHDR.	*/
	to_ehdr_ptr = (DocsisT_TLV_Array*) op_prg_mem_alloc (sizeof (DocsisT_TLV_Array));

	to_ehdr_ptr->count = from_ehdr_ptr->count;
	
	/* Allocate memory for TLV.	*/
	to_ehdr_ptr->tlv = (DocsisT_TLV*) op_prg_mem_alloc ((sizeof (DocsisT_TLV)) * from_ehdr_ptr->count);

	for (i = 0; i < from_ehdr_ptr->count; i++)
		{
		/* Set the type.	*/
		to_ehdr_ptr->tlv[i].type = from_ehdr_ptr->tlv [i].type;
		
		/* Set the length.	*/
		to_ehdr_ptr->tlv[i].length = from_ehdr_ptr->tlv [i].length;

		/* Allocate memory for values.	*/
		to_ehdr_ptr->tlv[i].value = (double*) op_prg_mem_alloc (sizeof (double) * from_ehdr_ptr->tlv [i].length);

		/* Set the values.	*/
		for (j = 0; j <from_ehdr_ptr->tlv[i].length; j++)
			{
			to_ehdr_ptr->tlv[i].value[j] = from_ehdr_ptr->tlv[i].value[j];
			}
		}

	FOUT;
	}


void
docsis_msg_mac_hdr_dealloc (DocsisT_MAC_Header* docsis_mac_hdr_ptr)
	{
	int 				i,j;

	/** Deallocate the docsis_mac_hdr structure **/
	FIN (docsis_msg_mac_hdr_dealloc (docsis_mac_hdr_ptr));

	/* Deallocate extended hdr info */
	if(docsis_mac_hdr_ptr->ehdr_tlv_array != OPC_NIL)
		{
		for(i = 0; i < docsis_mac_hdr_ptr->ehdr_tlv_array->count;i++)
			{			
			for (j = 0; j < docsis_mac_hdr_ptr->ehdr_tlv_array->tlv[i].length; j++)
				{
				/*op_prg_mem_free (&(docsis_mac_hdr_ptr->ehdr_tlv_array->tlv [i].value[j]));*/
				}
			
			/*op_prg_mem_free (&(docsis_mac_hdr_ptr->ehdr_tlv_array [i]));*/
					
			}
		}
	
	/* Finally deallocate the entire mac header structure */
	op_prg_mem_free (docsis_mac_hdr_ptr);

	FOUT;
	}


DocsisT_Mgmt_Msg_Header*
docsis_msg_mgmt_hdr_mem_alloc (void)
	{
	DocsisT_Mgmt_Msg_Header*	msg_hdr_ptr;
	static int					msg_hdr_pmo_defined = OPC_FALSE;
	static Pmohandle			msg_hdr_pmh;

	/** Alllocate memory and initialize management header. **/
	FIN (docsis_msg_mgmt_hdr_mem_alloc ());

	if (msg_hdr_pmo_defined == OPC_FALSE)
		{
		/* Define pool memory for management header.	*/
		msg_hdr_pmh = op_prg_pmo_define ("Docsis Mgmt Message Header", sizeof (DocsisT_Mgmt_Msg_Header), 100);

		/* Prevent redundant definition. */
		msg_hdr_pmo_defined = OPC_TRUE;
		}
	
	/* Allocate memory for structure */
	msg_hdr_ptr = (DocsisT_Mgmt_Msg_Header *) op_prg_pmo_alloc (msg_hdr_pmh);

	/* Initialize the header fields.	*/
	msg_hdr_ptr->da 		= DocsisC_Address_Unset;
	msg_hdr_ptr->sa 		= DocsisC_Address_Unset;
	msg_hdr_ptr->type 		= DocsisC_Mgmt_Msg_Type_Undef;
	msg_hdr_ptr->ch_id 		= DocsisC_Ch_Unset; 
		
	FRET (msg_hdr_ptr);
	}


DocsisT_Mgmt_Msg_Header*
docsis_msg_mgmt_hdr_create (int dest_addr, int src_addr, int msg_type, int ch_id)
	{
	DocsisT_Mgmt_Msg_Header* 	mng_header_ptr;
	
	/* Create management header */
	FIN (docsis_msg_mgmt_hdr_create (dest_addr, src_addr, msg_type, ch_id));

	/* Allocate memory for the header */
	mng_header_ptr = docsis_msg_mgmt_hdr_mem_alloc ();

	/* Fill in the information 		*/
	mng_header_ptr->da 		= dest_addr;
	mng_header_ptr->sa 		= src_addr;
	mng_header_ptr->ch_id 	= ch_id;
	mng_header_ptr->type 	= (DocsisT_Mgmt_Msg_Type) msg_type;

	FRET (mng_header_ptr);
	}


DocsisT_Mgmt_Msg_Header*
docsis_msg_mgmt_hdr_copy (DocsisT_Mgmt_Msg_Header* hdr_ptr)
	{
	DocsisT_Mgmt_Msg_Header* 		copy_hdr_ptr;

	/** Allocate memory for management header data structure  **/
	/** and copy the contents of the original header into it. **/
	FIN (docsis_msg_mgmt_hdr_copy (hdr_ptr));

	/* Allocate header memory from the pooled memory.					*/
	copy_hdr_ptr = docsis_msg_mgmt_hdr_mem_alloc ();

	/* Copy the header.							*/
	op_prg_mem_copy (hdr_ptr, copy_hdr_ptr, sizeof (DocsisT_Mgmt_Msg_Header));
	
	FRET (copy_hdr_ptr);
	}


void
docsis_msg_mgmt_hdr_dealloc (DocsisT_Mgmt_Msg_Header* hdr_ptr)
	{
	/** Deallocate the allocated memory. **/
	FIN (docsis_msg_mgmt_hdr_dealloc (hdr_ptr));

	/* Free the memory.	*/
	op_prg_mem_free (hdr_ptr);

	FOUT;
	}


Packet*
docsis_msg_ucd_create (int station_address, int ch_id)
	{
	Packet*						pkt_ptr;
	DocsisT_MAC_Header*			mac_hdr_ptr;
	DocsisT_Mgmt_Msg_Header*	mng_header_ptr;

	/** Create UCD message.			**/
	FIN (docsis_msg_ucd_create (station_address, ch_id));
	
	/* Create MAC header.			*/
	mac_hdr_ptr = docsis_msg_mac_hdr_create (DocsisC_Frame_Cntrl_Parm_Mgmt, DocsisC_Mac_Parm_Not_Used, DocsisC_Length_Unset, OPC_NIL);

	/* Create management header */
	mng_header_ptr = docsis_msg_mgmt_hdr_create (DOCSISC_BROADCAST_ADDR, station_address, DocsisC_Mgmt_Msg_Type_Ucd, ch_id);
	
	/* Create the packet.	*/
	pkt_ptr = op_pk_create_fmt ("docsis_mng_ucd");

	/* Set the MAC header.				*/
	op_pk_fd_set_ptr (pkt_ptr, 0, mac_hdr_ptr, DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE * 8, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));

	/* Set the management header.		*/
	op_pk_fd_set_ptr (pkt_ptr, 1, mng_header_ptr, DOCSISC_MSG_MNG_HDR_SIZE * 8, docsis_msg_mgmt_hdr_copy, docsis_msg_mgmt_hdr_dealloc, sizeof (DocsisT_Mgmt_Msg_Header));
	
	/* Set the size of the packet.	*/
	op_pk_total_size_set (pkt_ptr, DOCSISC_MSG_UCD_TOTAL_SIZE);

	/* Return the packet pointer.	*/
	FRET (pkt_ptr);
	}


int
docsis_cmts_send_ucd (Prohandle child_prohandle, int station_address, int up_ch_id, int dn_ch_id)
	{
	Packet*					frame_pkptr; 
	int						pk_size;
	Ici*					iciptr;
	
	/** Create and send UCD message.	**/
	FIN (docsis_cmts_send_ucd (child_prohandle, station_address, up_ch_id, dn_ch_id));

	/* Create a UCD message.                            */
	frame_pkptr = docsis_msg_ucd_create (station_address, up_ch_id);
	
	pk_size = (int) op_pk_total_size_get(frame_pkptr);

    /* Associate an ICI with the message to inform the child process about the  */
    /* downstream on which the message needs to be sent.                        */
    iciptr = op_ici_create ("docsis_cmts");
    op_ici_attr_set (iciptr, "channel_id", dn_ch_id);
    op_pk_ici_set (frame_pkptr, iciptr);
	
	/* Invoke the child process responsible for sending  */
	/* this message.                                     */
	op_pro_invoke (child_prohandle, frame_pkptr);
	
	FRET (pk_size);
	}


Packet*
docsis_msg_sync_create (int station_address)
	{
	Packet*						pkt_ptr;
	DocsisT_MAC_Header*			mac_hdr_ptr;
	DocsisT_Mgmt_Msg_Header*	mng_header_ptr;
	int							ch_id;

	/** Create a Timing Synchronization (SYNC) message.  **/
	FIN (docsis_msg_sync_create (station_address));

	ch_id = DOCSISC_ALL_CHANNELS; /* Message meant for CMs on all Upstream Channels */ 
	
	/* Create the MAC header.		*/
	mac_hdr_ptr = docsis_msg_mac_hdr_create (DocsisC_Frame_Cntrl_Parm_Mgmt, DocsisC_Mac_Parm_Not_Used, DocsisC_Length_Unset, OPC_NIL);

	/* Create the management header.	*/ 
	mng_header_ptr = docsis_msg_mgmt_hdr_create (DOCSISC_BROADCAST_ADDR, station_address, DocsisC_Mgmt_Msg_Type_Sync, ch_id);

	/* Create the packet.	*/
	pkt_ptr = op_pk_create_fmt ("docsis_mng_sync");

	/* Set the MAC header.				*/
	op_pk_fd_set_ptr (pkt_ptr, 0, mac_hdr_ptr, DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE * 8, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));

	/* Set the management header.		*/
	op_pk_fd_set_ptr (pkt_ptr, 1, mng_header_ptr, DOCSISC_MSG_MNG_HDR_SIZE * 8, docsis_msg_mgmt_hdr_copy, docsis_msg_mgmt_hdr_dealloc, sizeof (DocsisT_Mgmt_Msg_Header));

	/* Set the current time.		*/
	op_pk_fd_set_dbl (pkt_ptr, 2, op_sim_time (), DOCSISC_MSG_SYNC_FIELD_SIZE); 
	
	/* Set the size of the packet.	*/
	op_pk_total_size_set (pkt_ptr, DOCSISC_MSG_SYNC_TOTAL_SIZE * 8);
	
	/* Return the packet pointer.	*/
	FRET (pkt_ptr);
	}


int
docsis_cmts_send_sync (Prohandle  child_prohandle, int station_address, int dn_ch_id)
	{
	Packet*			frame_pkptr;
	Ici*			iciptr;
	int				pk_size;

	/** Create and send SYNC frame.		**/
	FIN (docsis_cmts_send_sync (child_prohandle, station_address, dn_ch_id));

	/* Create a SYNC message.                            */
	frame_pkptr = docsis_msg_sync_create (station_address);

	/* Associate an ICI with the message to inform the child process about the  */
	/* downstream on which the message needs to be sent.						*/
	iciptr = op_ici_create ("docsis_cmts");
	op_ici_attr_set (iciptr, "channel_id", dn_ch_id);
	op_pk_ici_set (frame_pkptr, iciptr);
	
	pk_size = (int)  op_pk_total_size_get (frame_pkptr);

	/* Invoke the child process responsible for sending  */
	/* this message.                                     */
	op_pro_invoke (child_prohandle, frame_pkptr);

	FRET (pk_size);	
	}


Packet*
docsis_msg_req_create (int station_address, int station_SID, int req_size, int req_type, int pkt_size, DocsisT_Ucd* ucd)
	{
	Packet*						pkt_ptr;
	DocsisT_MAC_Header*			mac_hdr_ptr;
	DocsisT_Channel_Info*		channel_info_ptr;

	FIN (docsis_msg_req_create (station_address, station_SID, req_size, req_type, pkt_size, ucd));

	/* Create the frame header. */
	mac_hdr_ptr = docsis_msg_mac_hdr_create (DocsisC_Frame_Cntrl_Parm_Req, req_size, station_SID, OPC_NIL);

	/* Create the frame.	*/
	pkt_ptr = op_pk_create_fmt ("docsis_req");

	/* Set the MAC header.				*/
	op_pk_fd_set_ptr (pkt_ptr, 0, mac_hdr_ptr, DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));

	/* Set the "Channel Info" field of the frame.	*/
	/* This field is not a part of a DOCSIS frame, but it is used	*/
	/* for simulation purposes. The values set here are accessed by	*/
	/* docsis pipeline stages.										*/
	channel_info_ptr = (DocsisT_Channel_Info*) op_prg_mem_alloc (sizeof (DocsisT_Channel_Info));
	
	channel_info_ptr->tx_freq 		= ucd->cmts_rx_freq;
	channel_info_ptr->tx_bw 		= ucd->cmts_rx_bw;
	channel_info_ptr->tx_data_rate 	= ucd->cmts_rx_data_rate;
	
	op_pk_fd_set_ptr (pkt_ptr, 3, channel_info_ptr, 0, 
		op_prg_mem_copy_create, op_prg_mem_free, sizeof (DocsisT_Channel_Info));

	/* Set the frame size.	*/
	op_pk_total_size_set (pkt_ptr, pkt_size * 8);

	FRET(pkt_ptr);
	}

void
docsis_msg_send_data (Packet* payload_ptr, Prohandle child_prohandle, int dest_addr, int src_addr, char* phs_profile_name_ptr, int up_ch_id, int dn_ch_id)
	{
	Packet*						pkt_ptr, *pdu_pkptr;
	Ici*						iciptr;

	/** Create and send data frame.		**/
	FIN (docsis_msg_send_data (pdu_ptr, child_prohandle, dest_addr, src_addr, up_ch_id, dn_ch_id));

	pdu_pkptr = docsis_msg_create_data_pdu (dest_addr, src_addr, up_ch_id, payload_ptr);
	
	pkt_ptr = docsis_msg_create_data_mac_pkt (DocsisC_Frame_Cntrl_Parm_Data, DocsisC_Length_Unset, pdu_pkptr);

	if (phs_profile_name_ptr != OPC_NIL)
		{
		/* Perform Payload Header Suppression	*/
		docsis_phs_suppress (pkt_ptr, phs_profile_name_ptr);
		}

    /* Associate an ICI with the message to inform the child process about the  */
    /* downstream on which the message needs to be sent.                        */
    iciptr = op_ici_create ("docsis_cmts");
    op_ici_attr_set (iciptr, "channel_id", dn_ch_id);
    op_pk_ici_set (pkt_ptr, iciptr);

	/* Invoke the child process responsible for sending  */
	/* this message.                                     */
	op_pro_invoke (child_prohandle, pkt_ptr);

	FOUT;
	}

Packet*
docsis_msg_cm_create_frag_data_pkt (Packet* pdu_ptr, int source_addr, int dest_address, DocsisT_TLV_Array* tlv_array, DocsisT_Ucd* ucd)
	{
	Packet*						pkt_ptr;
	DocsisT_MAC_Header*			mac_hdr_ptr;
	DocsisT_Channel_Info*		channel_info_ptr;

	/** Create and send fragmented data frame.		**/
	FIN (docsis_msg_cm_create_frag_data_pkt (pdu_ptr, source_addr, dest_addr, tlv_array, ucd));

	/* Create MAC header.		*/
	mac_hdr_ptr = docsis_msg_mac_hdr_create (DocsisC_Frame_Cntrl_Parm_Frag, DocsisC_Mac_Parm_Data, source_addr, tlv_array);

	/* Create the frame.			*/
	pkt_ptr = op_pk_create_fmt ("docsis_data");

	/* The size of the header for fragmented packets is 16 bytes - 10 bytes header, 2 bytes HCS, and 4 bytes CRC.	*/
	op_pk_fd_set_ptr (pkt_ptr, DOCSISC_PK_FD_INDEX_MAC_HDR, mac_hdr_ptr, DOCSISC_MSG_MAC_HDR_FRAG_SIZE * 8, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));

	/* Encapsulate the payload packet.				*/
    op_pk_fd_set_pkt (pkt_ptr, DOCSISC_PK_FD_INDEX_MAC_DATA, pdu_ptr, OPC_FIELD_SIZE_UNCHANGED);

	/* Set the "Channel Info" field of the frame.	*/
	/* This field is not a part of a DOCSIS frame, but it is used	*/
	/* for simulation purposes. The values set here are accessed by	*/
	/* docsis pipeline stages.										*/
	channel_info_ptr = (DocsisT_Channel_Info*) op_prg_mem_alloc (sizeof (DocsisT_Channel_Info));
	
	channel_info_ptr->tx_freq 		= ucd->cmts_rx_freq;
	channel_info_ptr->tx_bw 		= ucd->cmts_rx_bw;
	channel_info_ptr->tx_data_rate 	= ucd->cmts_rx_data_rate;
		
	op_pk_fd_set_ptr (pkt_ptr, DOCSISC_PK_FD_INDEX_MAC_CH_INFO, channel_info_ptr, 0, 
		op_prg_mem_copy_create, op_prg_mem_free, sizeof (DocsisT_Channel_Info));

	FRET (pkt_ptr);
	}



Packet*
docsis_msg_rng_rsp_create (int dest_addr, double pk_delay, int src_addr, int ch_id)
	{
	Packet*						pkt_ptr;
	DocsisT_Mgmt_Msg_Header*	pdu_hdr_ptr;
	DocsisT_MAC_Header* 		mac_hdr_ptr;
	double*						rsp_info_ptr;

	/** Creates ranging response frame.	**/
	FIN (docsis_msg_rng_rsp_create (cm_sid, pk_delay, station_addr, ch_id));

	/* Create MAC header.		*/
	mac_hdr_ptr = docsis_msg_mac_hdr_create (DocsisC_Frame_Cntrl_Parm_Mgmt, DocsisC_Mac_Parm_Not_Used, DocsisC_Length_Unset, OPC_NIL);

	/* Create packet PDU Header.	*/
	pdu_hdr_ptr = docsis_msg_mgmt_hdr_create (dest_addr, src_addr, DocsisC_Mgmt_Msg_Type_Rng_Rsp, ch_id);
	
	/* Create the frame.			*/
	pkt_ptr = op_pk_create_fmt ("docsis_mng_req_rng");

	/* Set the MAC header.				*/
	op_pk_fd_set_ptr (pkt_ptr, 0, mac_hdr_ptr, DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE * 8, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));

	/* Set the management header.		*/
	op_pk_fd_set_ptr (pkt_ptr, 1, pdu_hdr_ptr, DOCSISC_MSG_MNG_HDR_SIZE * 8, docsis_msg_mgmt_hdr_copy, docsis_msg_mgmt_hdr_dealloc, sizeof (DocsisT_Mgmt_Msg_Header));

	/* Allocate memory for response information.	*/
	rsp_info_ptr = (double*) op_prg_mem_alloc (sizeof (double));

	/* Set packet delay.	*/
	*rsp_info_ptr = pk_delay;
	
	/* Encapsulate the response info.				*/
    op_pk_fd_set_ptr (pkt_ptr, 2, rsp_info_ptr, DOCSISC_MSG_RNG_RSP_FIELD_SIZE * 8, op_prg_mem_copy_create, op_prg_mem_free, sizeof (double));
	
	/* Return the packet pointer.	*/
   	FRET (pkt_ptr);
	}


int
docsis_msg_cmts_send_rng_rsp (Prohandle	child_prohandle, int dest_addr, double pk_delay, int source_addr, int up_ch_id, int dn_ch_id)
	{
	Packet*		pkt_ptr;
	int			pk_size;
	Ici*		iciptr;
	
	/** Create and send Ranging Response frame.	**/
	FIN (docsis_msg_cmts_send_rng_rsp (child_prohandle, dest_addr, pk_delay, source_addr, up_ch_id, dn_ch_id));

	/* Create a RNG_RSP message.                         */
	pkt_ptr = docsis_msg_rng_rsp_create (dest_addr, pk_delay, source_addr, up_ch_id);
	
	pk_size = (int) op_pk_total_size_get (pkt_ptr);

	/* Associate an ICI with the message to inform the child process about the  */
	/* downstream on which the message needs to be sent.						*/
	iciptr = op_ici_create ("docsis_cmts");
	op_ici_attr_set (iciptr, "channel_id", dn_ch_id);
	op_pk_ici_set (pkt_ptr, iciptr);

	/* Invoke the child process responsible for sending  */
	/* this message.                                     */
	op_pro_invoke (child_prohandle, pkt_ptr);

	FRET (pk_size);
	}


/**** MAP***/

DocsisT_MAP*
docsis_map_mem_alloc (void)
	{
	DocsisT_MAP*				map_ptr;


	/** Allocate memory for MAP structure **/
	FIN (docsis_map_mem_alloc ());

	map_ptr = (DocsisT_MAP*) op_prg_mem_alloc (sizeof (DocsisT_MAP));

	/* Initialize values in structure */
	map_ptr->alloc_start_time 	= OPC_DBL_INFINITY;
	map_ptr->ack_time			= OPC_DBL_INFINITY;
	map_ptr->map_time			= OPC_DBL_INFINITY; ;

	FRET (map_ptr);
	}


void
docsis_msg_map_free (DocsisT_MAP*  map_ptr)
	{

	/** Free MAP data structure.	**/
	FIN (docsis_msg_map_free (map_ptr));
	
	/* Deallocate memory for the MAP.                     */
	op_prg_mem_free (map_ptr);

	FOUT;
	}


void
docsis_map_copy (DocsisT_MAP* from_map_ptr, DocsisT_MAP* to_map_ptr)
	{

	/** Copy the contents of the MAP.	**/
	FIN (docsis_map_copy (from_map_ptr, to_map_ptr));

	/* Allocate memory for MAP DS and copy MAP elements.	*/
	to_map_ptr = (DocsisT_MAP*) op_prg_mem_copy_create (from_map_ptr, sizeof (DocsisT_MAP));

	FOUT;
	}


Packet*
docsis_cmts_create_init_map (int station_addr, double last_ack_time, double map_end_time, double slot_offset, int ch_id)
	{
	Packet*						pkt_ptr;
	DocsisT_MAP*  				map_ptr;
	DocsisT_Mgmt_Msg_Header*	mng_hdr_ptr;
	DocsisT_MAC_Header* 		mac_hdr_ptr;

	/** Creates MAP frame.	**/
	FIN (docsis_cmts_create_init_map (station_addr, last_ack_time, map_end_time, slot_offset, ch_id));

	/* Create MAC header.		*/
	mac_hdr_ptr = docsis_msg_mac_hdr_create (DocsisC_Frame_Cntrl_Parm_Mgmt, DocsisC_Mac_Parm_Not_Used, DocsisC_Length_Unset, OPC_NIL);

	/* Create packet Management Header.	*/
	mng_hdr_ptr = docsis_msg_mgmt_hdr_create (DOCSISC_BROADCAST_ADDR, station_addr, DocsisC_Mgmt_Msg_Type_Map, ch_id);
	
	/* Create the frame.			*/
	pkt_ptr = op_pk_create_fmt ("docsis_mng_map");

	/* Set the MAC header.				*/
	op_pk_fd_set_ptr (pkt_ptr, 0, mac_hdr_ptr, DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE * 8, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));

	/* Set the management header.		*/
	op_pk_fd_set_ptr (pkt_ptr, 1, mng_hdr_ptr, DOCSISC_MSG_MNG_HDR_SIZE * 8, docsis_msg_mgmt_hdr_copy, docsis_msg_mgmt_hdr_dealloc, sizeof (DocsisT_Mgmt_Msg_Header));
		
	/* Create the structure that holds the timing        */
	/* information.  Fill in the timing information.     */
	map_ptr = docsis_map_mem_alloc ();

	map_ptr->alloc_start_time	= slot_offset;
	map_ptr->ack_time			= last_ack_time;
	map_ptr->map_time			= map_end_time;

	/* Set the MAP field of the frame.	*/
	op_pk_fd_set_ptr (pkt_ptr, 2, map_ptr,  DOCSISC_MSG_BASE_MAP_SIZE * 8, op_prg_mem_copy_create, docsis_msg_map_free, sizeof (DocsisT_MAP));

	FRET (pkt_ptr);
	}


Packet* 
docsis_cmts_create_map (int station_addr, DocsisT_Lev_Data* ld_ptr, int ch_id)
	{
	Packet*						pkt_ptr;
	DocsisT_MAP*  				map_ptr;
	DocsisT_Mgmt_Msg_Header*	mng_hdr_ptr;
	DocsisT_MAC_Header* 		mac_hdr_ptr;
	
	FIN (docsis_cmts_create_map (station_addr, ld_ptr, ch_id));

	/* Create MAC header.		*/
	mac_hdr_ptr = docsis_msg_mac_hdr_create (DocsisC_Frame_Cntrl_Parm_Mgmt, DocsisC_Mac_Parm_Not_Used, DocsisC_Length_Unset, OPC_NIL);

	/* Create packet PDU Header.	*/
	mng_hdr_ptr = docsis_msg_mgmt_hdr_create (DOCSISC_BROADCAST_ADDR, station_addr, DocsisC_Mgmt_Msg_Type_Map, ch_id);
	
	/* Create the frame.			*/
	pkt_ptr = op_pk_create_fmt ("docsis_mng_map");

	/* Set the MAC header.				*/
	op_pk_fd_set_ptr (pkt_ptr, 0, mac_hdr_ptr, DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE * 8, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));

	/* Set the management header.		*/
	op_pk_fd_set_ptr (pkt_ptr, 1, mng_hdr_ptr, DOCSISC_MSG_MNG_HDR_SIZE * 8, docsis_msg_mgmt_hdr_copy, docsis_msg_mgmt_hdr_dealloc, sizeof (DocsisT_Mgmt_Msg_Header));
		
	/* Create the structure that holds the timing        */
	/* information.  Fill in the timing information.     */
	map_ptr = docsis_map_mem_alloc ();
	
	/* Fill in the information 		*/
	map_ptr->alloc_start_time	= ld_ptr->map_start_time;
	map_ptr->ack_time			= ld_ptr->last_ack;
	map_ptr->map_time			= ld_ptr->map_time;

	/* Set the MAP field of the frame.	*/
	op_pk_fd_set_ptr (pkt_ptr, 2, map_ptr,  (DOCSISC_MSG_BASE_MAP_SIZE + (4*DOCSISC_MSG_IE_SIZE))  * 8, op_prg_mem_copy_create, docsis_msg_map_free, sizeof (DocsisT_MAP));
	
	FRET (pkt_ptr);
	}


int
docsis_cmts_send_init_map (Prohandle child_prohandle, int station_address, double last_ack_time, double map_end_time, double slot_offset, int up_ch_id, int dn_ch_id)
	{
	Packet*		frame_pkptr;
	int			pk_size;
	Ici*		iciptr;
	
	/** Send MAP message.	*/
	FIN (docsis_cmts_send_init_map (station_address, last_ack_time, map_end_time, slot_offset, up_ch_id, dn_ch_id));

	/* Create a map message.     */
	frame_pkptr = docsis_cmts_create_init_map (station_address, last_ack_time, map_end_time, slot_offset, up_ch_id);
	
	pk_size = (int) op_pk_total_size_get (frame_pkptr);

	 /* Associate an ICI with the message to inform the child process about the  */
     /* downstream on which the message needs to be sent.                        */
     iciptr = op_ici_create ("docsis_cmts");
     op_ici_attr_set (iciptr, "channel_id", dn_ch_id);
     op_pk_ici_set (frame_pkptr, iciptr);
	
	/* Invoke the child process responsible for sending  */
	/* this message.                                     */
	op_pro_invoke (child_prohandle, frame_pkptr);

	FRET (pk_size);
	}


int
docsis_cmts_send_map (Prohandle child_prohandle, int station_address, DocsisT_Lev_Data* ld_ptr, int up_ch_id, int dn_ch_id)
	{
	Packet*						frame_pkptr;
	int							pk_size;
	Ici*						iciptr;

	FIN (docsis_cmts_send_map (child_prohandle, station_address, ld_ptr, up_ch_id, dn_ch_id));

	/* Create a map message.                            */
	frame_pkptr = docsis_cmts_create_map (station_address, ld_ptr, up_ch_id);

	/* Get the packet size	*/
	pk_size = (int) op_pk_total_size_get (frame_pkptr);

     /* Associate an ICI with the message to inform the child process about the  */
     /* downstream on which the message needs to be sent.                        */
     iciptr = op_ici_create ("docsis_cmts");
     op_ici_attr_set (iciptr, "channel_id", dn_ch_id);
     op_pk_ici_set (frame_pkptr, iciptr);
	
	/* Invoke the child process responsible for sending  */
	/* this message.                                     */
	op_pro_invoke (child_prohandle, frame_pkptr);

	FRET (pk_size);
	}


DocsisT_Mgmt_Msg_Header*
docsis_msg_mng_header_access (Packet* packet_ptr)
	{
	DocsisT_Mgmt_Msg_Header*	msg_header_ptr;
	Packet*						pdu_ptr;
	
	FIN (docsis_msg_mng_header_access (packet_ptr));
	
	/* Data packets have the PDU header inside the MAC packet. Control packets have the mgmt header outside.	*/
	if (op_pk_nfd_exists (packet_ptr, "MAC Management Header"))	
		op_pk_nfd_access (packet_ptr, "MAC Management Header", &msg_header_ptr);
	else
		{
		op_pk_fd_get_pkt (packet_ptr, DOCSISC_PK_FD_INDEX_MAC_DATA, &pdu_ptr);
		op_pk_fd_access_ptr (pdu_ptr, DOCSISC_PK_FD_INDEX_PDU_HDR, &msg_header_ptr);
		op_pk_fd_set_pkt (packet_ptr, DOCSISC_PK_FD_INDEX_MAC_DATA, pdu_ptr, OPC_FIELD_SIZE_UNCHANGED);
		}	

	FRET (msg_header_ptr);
	}

Packet* docsis_msg_create_data_pdu (int dest_addr, int src_addr, int ch_id, Packet* payload_pkptr)
	{
	Packet* 					docsis_pdu_ptr;
	DocsisT_Mgmt_Msg_Header* 	pdu_hdr_ptr; 

	FIN (docsis_msg_create_data_pdu ());

	pdu_hdr_ptr = docsis_msg_mgmt_hdr_create (dest_addr, src_addr, DocsisC_Mgmt_Msg_Type_Data, ch_id);
	docsis_pdu_ptr = op_pk_create_fmt ("docsis_pdu");
	op_pk_fd_set_ptr (docsis_pdu_ptr, DOCSISC_PK_FD_INDEX_PDU_HDR, pdu_hdr_ptr, OPC_FIELD_SIZE_UNCHANGED, docsis_msg_mgmt_hdr_copy, docsis_msg_mgmt_hdr_dealloc, sizeof (DocsisT_Mgmt_Msg_Header));
	op_pk_fd_set_pkt (docsis_pdu_ptr, DOCSISC_PK_FD_INDEX_PDU_DATA, payload_pkptr, OPC_FIELD_SIZE_UNCHANGED);

	FRET (docsis_pdu_ptr);
	}
	
Packet* docsis_msg_create_data_mac_pkt (DocsisT_Frame_Cntrl_Parm fc_param, int len_sid, Packet* docsis_pdu_ptr)
	{
	DocsisT_MAC_Header*			mac_hdr_ptr;
	Packet*						mac_pkt_ptr;	

	FIN (docsis_msg_create_data_mac_pkt ());

	mac_hdr_ptr = docsis_msg_mac_hdr_create (fc_param, DocsisC_Mac_Parm_Data, len_sid, OPC_NIL);
	mac_pkt_ptr = op_pk_create_fmt ("docsis_data");
	op_pk_fd_set_ptr (mac_pkt_ptr, DOCSISC_PK_FD_INDEX_MAC_HDR, mac_hdr_ptr, OPC_FIELD_SIZE_UNCHANGED, docsis_msg_mac_hdr_copy, docsis_msg_mac_hdr_dealloc, sizeof (DocsisT_MAC_Header));
    op_pk_fd_set_pkt (mac_pkt_ptr, DOCSISC_PK_FD_INDEX_MAC_DATA, docsis_pdu_ptr, OPC_FIELD_SIZE_UNCHANGED);

	FRET (mac_pkt_ptr);
	}

	
