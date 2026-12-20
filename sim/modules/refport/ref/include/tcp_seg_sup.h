/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tcp_seg_sup.h (3153 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/** tcp_seg_sup.h						**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_TCP_SEG_SUP_H_INCLUDED_
#define _TCP_SEG_SUP_H_INCLUDED_

/** Include directives.	**/
#include <opnet.h>
#include "oms_dt.h"
#include "tcp_v3.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* Size of TCP Timestamp option in bytes.   */
#define TCPC_SEG_TIMESTAMP_SIZE          	12

/* Size (in bytes) of kind-length block in the option fields of the TCP header.	*/
#define TCPC_KIND_LENGTH_BLOCK_SIZE			2

/* Data structure for fields in the	*/
/* tcp segment.						*/
typedef struct
    {
	int				src_port;
	int				dest_port;
	unsigned int	seq_num;
	unsigned int	ack_num; 
	unsigned int	rcv_win;
	int				urgent_pointer;
	int				data_len;

	/* The following represents bytes 13 and 14 of the TCP header.			*/
	/*																		*/
	/*    0   1   2   3   4   5   6   7   8   9  10  11  12  13  14  15		*/
	/*  +---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+	*/
	/*  |               |               | C | E | U | A | P | R | S | F |	*/
 	/*  | Header Length |    Reserved   | W | C | R | C | S | S | Y | I |	*/
	/*  |               |               | R | E | G | K | H | T | N | N |	*/
	/*  +---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+---+	*/
	/*																		*/
	TcpT_Flag		flags;		/* Information from bits 8 through 15.		*/

	/* The following two fields are not part of	*/
	/* the standard TCP header, but are used in	*/
	/* the OPNET TCP model for enhancing the	*/
	/* simulation performance. Each TCP process	*/
	/* assigns itself a unique "key" which can	*/
	/* be used to perform fast lookup when ever	*/
	/* is a need to match a connection ID.		*/
	OmsT_Dt_Key		local_key;
	OmsT_Dt_Key		remote_key;
    } TcpT_Seg_Fields;

/* Data structure for segment field containing TCP timestamp option.	*/
typedef struct
	{
	unsigned int	timestamp_value;	/* Timestamp value			*/
	unsigned int	timestamp_echo;		/* Timestamp echo reply.	*/
	} TcpT_Seg_Option_TS;

/* Function Prototypes.	*/
TcpT_Seg_Fields*   	tcp_seg_fdstruct_create (void);
TcpT_Seg_Fields*   	tcp_seg_fdstruct_copy (TcpT_Seg_Fields* pk_fd_ptr);
void        		tcp_seg_fdstruct_destroy (TcpT_Seg_Fields* pk_fdstruct_ptr);
void				tcp_seg_fdstruct_print (TcpT_Seg_Fields* pk_fdstruct_ptr);
void				tcp_seg_fields_pkprint (void* arg_field_ptr, Prg_List* output_list);
void				tcp_seg_msg_print (const char* dir_str, TcpT_Seq seq, TcpT_Seq ack_num, 
						TcpT_Size len, TcpT_Flag flags);
void				tcp_seg_timestamp_set (Packet* seg_ptr, 
						unsigned int echoed_timestamp, unsigned int my_timestamp);
void				tcp_seg_timestamp_pkprint (void* arg_field_ptr, Prg_List* output_list);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _TCP_SEG_SUP_H_INCLUDED_ */

