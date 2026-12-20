/* PROVENANCE: the reference's own include/tcp_support.h, VERBATIM and unmodified.
 *   size: 1328 bytes, dated 2008-01-21; taken 2026-12-21. Everything below is the reference's.
 * Needed by ref/src/tcp_support.ex.c; the three headers it includes are already here.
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

/* Protect against multiple includes.	*/
#ifndef _TCP_SUPPORT_H_INCL_
#define _TCP_SUPPORT_H_INCL_

#include	<opnet.h>
#include	<tcp_v3.h>
#include	<oms_dt.h>
#include	<ip_addr_v4.h>

EXTERN_C_BEGIN

TcpT_Tcb*	tcp_tcb_from_id (OmsT_Dt_Handle tcp_dt_handle, TcpT_Conn_Id id, OmsT_Dt_Key local_key);
TcpT_Tcb*	tcp_tcb_from_addrs (OmsT_Dt_Handle tcp_dt_handle, List* tcb_list, Log_Handle ll_loghndl,
				OmsT_Dt_Key local_key, OmsT_Dt_Key remote_key, TcpT_Port loc_port,
				InetT_Address rem_addr, TcpT_Port rem_port);
TcpT_Tcb*	tcp_tcb_listen_state_from_addrs (OmsT_Dt_Handle tcp_dt_handle, List* tcb_list,
				Log_Handle ll_loghndl, OmsT_Dt_Key local_key, OmsT_Dt_Key remote_key,
				TcpT_Port loc_port, InetT_Address rem_addr, TcpT_Port rem_port);
TcpT_Tcb*	tcp_tcb_best_match (List* tcb_list, Log_Handle ll_loghndl, TcpT_Port loc_port,
				InetT_Address rem_addr, TcpT_Port rem_port);
EXTERN_C_END

#endif /* #ifndef _TCP_SUPPORT_H_INCL_ */
