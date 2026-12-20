/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, tcp/tcp_support.ex.c
 *   size:   8257 bytes, dated 2008-01-21
 *   taken:  2026-12-21
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * It supplies tcp_tcb_from_id for tpal_v3's closure, with three more TCB lookups beside it.
 */
/* Support functions for the TCP model	*/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.		*/
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#include <opnet.h>
#include <tcp_v3.h>
#include <tcp_support.h>
#include <oms_dt.h>
#include <string.h>

TcpT_Tcb*
tcp_tcb_from_id (OmsT_Dt_Handle tcp_dt_handle, TcpT_Conn_Id id, OmsT_Dt_Key local_key)
	{
	TcpT_Tcb*			tcb_ptr = OPC_NIL;
	char				debug_msg [256];
	
	/** Find the TCB with the given connection id	**/
	/** in the TCB list.  Returns a pointer to the	**/
	/** TCB record, or NIL if no match is found.	**/

	FIN (tcp_tcb_from_id (tcp_dt_handle, id, local_key));

	/* If no connection is specified, none can be returned. */
	if (id == TCPC_CONN_ID_UNSPEC)
		FRET (OPC_NIL);

    if (local_key != OmsC_Dt_Key_Undefined)
		{
         tcb_ptr = (TcpT_Tcb *) oms_dt_item_info_get (tcp_dt_handle, local_key);

         if (tcb_ptr == OPC_NIL)
			 {
#ifndef OPD_NO_DEBUG
			 if (op_prg_odb_ltrace_active ("tcp"))
				 {
				 sprintf (debug_msg, "Expected connection id = %d (local key = %d)\n", id, local_key);
				 op_prg_odb_print_minor ("Unable to find matching socket.", debug_msg, OPC_NIL);
				 }
#endif
			 }
         else if (tcb_ptr->conn_id == id)
			 {
             FRET (tcb_ptr);
             }
#ifndef OPD_NO_DEBUG
         else
			 {
			 if (op_prg_odb_ltrace_active ("tcp"))
				 {
				 sprintf (debug_msg, "Expected connection id = %d (local key = %d)\n", id, local_key);
				 op_prg_odb_print_minor ("Unable to find matching connection ID.", debug_msg, OPC_NIL);
				 }
			 }
#endif
		 }
              
	FRET (OPC_NIL);
	}


TcpT_Tcb*
tcp_tcb_from_addrs (OmsT_Dt_Handle tcp_dt_handle, List* tcb_list, Log_Handle ll_loghndl,
	OmsT_Dt_Key local_key, OmsT_Dt_Key remote_key, TcpT_Port loc_port,
	InetT_Address rem_addr, TcpT_Port rem_port) 
	{
	TcpT_Tcb*			tcb_ptr;
	PrgT_List_Cell * cell_ptr;

	/** Find the TCB with the given socket address information	**/
	/** in the TCB list.  Returns a pointer to the TCB record,	**/
	/** or NIL if no match is found.							**/

	FIN (tcp_tcb_from_addrs (tcp_dt_handle, local_key, remote_key, loc_port, rem_addr, rem_port));

	/* Determine if the supplied "local_key" is a valid "key".	*/
	if (local_key != OmsC_Dt_Key_Undefined)
		{
		/* We have a valid key. Access the associated item		*/
		/* information from the dispatch table.					*/
		tcb_ptr = (TcpT_Tcb *) oms_dt_item_info_get (tcp_dt_handle, local_key);
		if (tcb_ptr != OPC_NIL)
			{
			/* If the remote key has not been yest set, set it.	*/
			if (tcb_ptr->remote_key == OmsC_Dt_Key_Undefined)
				tcb_ptr->remote_key = remote_key;
			}

		FRET (tcb_ptr);
		}
	else
		{
       		for (cell_ptr = prg_list_head_cell_get (tcb_list);
		     cell_ptr; cell_ptr = prg_list_cell_next_get (cell_ptr))
			{
			tcb_ptr = (TcpT_Tcb *) prg_list_cell_data_get (cell_ptr);
		   	if (tcb_ptr == OPC_NIL)
				op_prg_log_entry_write (ll_loghndl,
						"Error in function tcp_tcb_from_addrs: unable to get TCB from list.");
			else if (loc_port == tcb_ptr->local_port && rem_port == tcb_ptr->rem_port &&
				(inet_address_equal (rem_addr, tcb_ptr->rem_addr)))
				{				
				/* If the remote key has not been yest set, set it.	*/
				if (tcb_ptr->remote_key == OmsC_Dt_Key_Undefined)
					tcb_ptr->remote_key = remote_key;

				FRET (tcb_ptr);
				}
			}
		}

	FRET (OPC_NIL);
	}

TcpT_Tcb*
tcp_tcb_listen_state_from_addrs (OmsT_Dt_Handle tcp_dt_handle, List* tcb_list,
	Log_Handle ll_loghndl, OmsT_Dt_Key local_key, OmsT_Dt_Key remote_key,
	TcpT_Port loc_port, InetT_Address rem_addr, TcpT_Port rem_port) 
	{
	TcpT_Tcb*			tcb_ptr;
	PrgT_List_Cell* cell_ptr;

	/** Find the TCB in a "LISTEN" state with the given socket 	**/
	/** address information in the TCB list.  Returns a pointer **/
	/** to the TCB record, or NIL if no match is found.			**/

	FIN (tcp_tcb_listen_state_from_addrs (local_key, remote_key, loc_port, rem_addr, rem_port));

	/* Determine if the supplied "local_key" is a valid "key".	*/
	if (local_key != OmsC_Dt_Key_Undefined)
		{
		/* We have a valid key. Access the associated item		*/
		/* information from the dispatch table.					*/
		tcb_ptr = (TcpT_Tcb *) oms_dt_item_info_get (tcp_dt_handle, local_key);
		if (tcb_ptr != OPC_NIL)
			{
			/* If the remote key has not been yest set, set it.	*/
			if (tcb_ptr->remote_key == OmsC_Dt_Key_Undefined)
				tcb_ptr->remote_key = remote_key;			
			}

		FRET (tcb_ptr);
		}
	else
		{
		for (cell_ptr = prg_list_head_cell_get (tcb_list);
		     cell_ptr; cell_ptr = prg_list_cell_next_get (cell_ptr))
			{
			tcb_ptr = (TcpT_Tcb *) prg_list_cell_data_get (cell_ptr);

			if (tcb_ptr == OPC_NIL)
				op_prg_log_entry_write (ll_loghndl,
						"Error in function tcp_tcb_from_addrs: unable to get TCB from list.");
			else if ((loc_port == tcb_ptr->local_port && rem_port == tcb_ptr->rem_port &&
				(inet_address_equal (rem_addr, tcb_ptr->rem_addr))) && (strcmp (tcb_ptr->state_name, "LISTEN") == 0))
				{
				/* If the remote key has not been yest set, set it.	*/
				if (tcb_ptr->remote_key == OmsC_Dt_Key_Undefined)
					tcb_ptr->remote_key = remote_key;
				
				FRET (tcb_ptr);
				}
			}
		}

	FRET (OPC_NIL);
	}

TcpT_Tcb*
tcp_tcb_best_match (List* tcb_list, Log_Handle ll_loghndl, TcpT_Port loc_port,
	InetT_Address rem_addr, TcpT_Port rem_port)
	{
	TcpT_Tcb*			best_tcb_ptr = OPC_NIL;
	int					best_num_matches = 0;					
	TcpT_Tcb*			tcb_ptr;
	int					num_matches;
	PrgT_List_Cell * cell_ptr;

	/** Find the "best match" TCB for the given address	**/
	/** information, based on the following criteria:	**/
	/**  *  The selected TCB must match the specified 	**/
	/**     local port address exactly.					**/
	/**  *  None of the address information specified	**/
	/**     in the TCB conflicts with any of the		**/
	/**     given address information.					**/
	/** The "best match" is the TCB that meets the		**/
	/** above conditions, and has the fewest			**/
	/** unspecified address values.  If a match is		**/
	/** found, fill in the missing address information	**/
	/** in the TCB.										**/
	FIN (tcp_tcb_best_match (tcb_list, ll_loghndl, loc_port, rem_addr, rem_port));

	for (cell_ptr = prg_list_head_cell_get (tcb_list);
	     cell_ptr; cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		tcb_ptr = (TcpT_Tcb *) prg_list_cell_data_get (cell_ptr);
		if (tcb_ptr == OPC_NIL)
			{
			/* Error: Move on to the next TCB in the list. */
			op_prg_log_entry_write (ll_loghndl,
					"Error in function tcp_tcb_best_match: unable to get TCB from list.");
			continue;
			}
		num_matches = 0;
		if (tcb_ptr->local_port == loc_port)
			{
			num_matches++;

			/* For each of the address values, if there is	*/
			/* a mismatch, 'continue' processing, thus		*/
			/* moving on to the next TCB.					*/
			if (inet_address_valid (tcb_ptr->rem_addr))
				{
				if (inet_address_equal (tcb_ptr->rem_addr, rem_addr))
					num_matches++;
				else
					continue;
				}
			 
			if (tcb_ptr->rem_port != TCPC_PORT_UNSPEC)
				{
				if (tcb_ptr->rem_port == rem_port)
					num_matches++;
				else
					continue;
				}

			/* If this is a better match than the previous		*/
			/* best match, make this TCB the new best match.	*/				
			if (num_matches > best_num_matches)
				{
				/* Do not use a session that was reset using passive	*/
				/* reset. Such a session will not have its stream 		*/
				/* index set. This is because this session has not yet 	*/
				/* been bound with an application session.				*/
				if (tcb_ptr->strm_index == TCPC_UNINIT_STREAM)
					continue;
				
				best_tcb_ptr = tcb_ptr;
				best_num_matches = num_matches;
				}
			}
		}

	if (best_tcb_ptr != OPC_NIL)
		{
		/* Set the missing address information in the TCB. */
		/* before doing so release any previous allocation */
		/* best_tcb_ptr->rem_addr by doing a destroy.	   */
		inet_address_destroy (best_tcb_ptr->rem_addr);

		/* Now, Set the missing address information.	   */
		best_tcb_ptr->rem_addr = inet_address_copy (rem_addr);
		best_tcb_ptr->rem_port = rem_port;
		}
	
	FRET (best_tcb_ptr);  													
	}
