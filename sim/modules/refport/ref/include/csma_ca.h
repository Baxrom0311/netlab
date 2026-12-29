/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/csma_ca.h (1020 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of 802_15_4_mac, csma_ca, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/****************************************/
/*              Copyright (c) 1987-2008                 */
/*              by OPNET Technologies, Inc.             */
/*              (A Delaware Corporation)                */
/*      7255 Woodmont Av., Suite 250            */
/*     Bethesda, MD 20814, U.S.A.       */
/*                      All Rights Reserved.            */
/****************************************/

#ifndef	_CSMA_CA_H_INCLUDED_
#define _CSMA_CA_H_INCLUDED_

/* Constants		 */
#define WPANC_CSMA_MAX_BACKOFF_EXP		5

/* Interrupt codes 	 */
#define WPANC_TX_FAILURE				-10
#define WPANC_TX_SUCCESS				-20
#define WPANC_PARENT_LOST 				18

/* Data frame fields */
#define WPANC_MAC_ACK_FIELD_INDEX 			1000
#define WPANC_MAC_PHOP_FIELD_INDEX 			1001
#define WPANC_MAC_SEQ_NUM_FIELD_INDEX 		1002
#define WPANC_MAC_STATHANDLES_FIELD_INDEX 	1003
	
typedef struct
	{
	double 		symbol_rate;
	Packet* 	retry_csma_trans_pkptr;
	int 		is_retransmission;
	double		rx_power_threshold;
	} 
	WPAN_Modmem_Info;

#endif
