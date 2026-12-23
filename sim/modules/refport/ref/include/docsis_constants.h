/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis_constants.h (6330 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis/docsis_attribute_definer.pr.c.
 */
/* docsis_constants.h					*/
/* Definition of all DOCSIS model		*/
/* constants.							*/


/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DOCSIS_CONSTANTS_H_INCLUDED_
#define _DOCSIS_CONSTANTS_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include <stdio.h>
#include <stdarg.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Constant used if an attribute or parameter does not apply to a service.  */
#define DOCSISC_NON_APPL                   -1

/* Default upstream channel.	*/
#define	DOCSISC_DFLT_UPSTRM_CH				0

/** Constants used for packet sizes	(bytes)	  **/

/* Headers.						*/
#define DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE	6
#define DOCSISC_MSG_MNG_HDR_SIZE			24 /* Includes CRC	*/
#define DOCSISC_MSG_PDU_HDR_SIZE			18
#define DOCSISC_MSG_MAC_HDR_FRAG_SIZE		16 /* Includes CRC	*/
#define DOCSISC_MSG_MAC_EHDR_ACK_SIZE		2
#define DOCSISC_MSG_MAC_EHDR_REQ_SIZE		3

/* SYNC message.				*/
#define DOCSISC_MSG_SYNC_FIELD_SIZE			4
#define DOCSISC_MSG_SYNC_TOTAL_SIZE			34

/* REQ message.					*/ 
#define DOCSISC_MSG_REQ_TOTAL_SIZE			6	

/* UCD message.					*/
#define	DOCSISC_MSG_UCD_TOTAL_SIZE			240
#define	DOCSISC_MSG_UCD_FIELD_SIZE			210
	
/* MAP message.					*/
#define DOCSISC_MSG_BASE_MAP_SIZE			16	
#define DOCSISC_MSG_IE_SIZE					4
#define DOCSISC_MSG_MAP_MAX_NUM_IE			240
#define DOCSISC_MAX_MAP_IES					240
#define DOCSISC_MAX_MAP_SLOTS				4096
#define DOCSISC_MSG_MAP_TOTAL_SIZE           62

/* Ranging Request message.		*/
#define	DOCSISC_MSG_RNG_REQ_FIELD_SIZE		4	
#define	DOCSISC_MSG_RNG_REQ_TOTAL_SIZE		34

/* Ranging Response message.	*/
#define	DOCSISC_MSG_RNG_RSP_FIELD_SIZE		28
#define	DOCSISC_MSG_RNG_RSP_TOTAL_SIZE		58

/* Registration Request message.*/
#define	DOCSISC_MSG_REG_REQ_FIELD_SIZE		53
#define	DOCSISC_MSG_REG_REQ_TOTAL_SIZE  	83
	
/* Registration Response message.*/
#define	DOCSISC_MSG_REG_RSP_FIELD_SIZE		54
#define	DOCSISC_MSG_REG_RSP_TOTAL_SIZE  	84

/* Length of extended headers.	*/
#define	DOCSISC_EHDR_LENGTH_REQUEST	2
#define	DOCSISC_EHDR_LENGTH_ACK		1
#define	DOCSISC_EHDR_LENGTH_FRAG	2

/** Qos Constants for RTP service.	**/
#define DOCSISC_QOS_RT_SYNC_INTERVAL_MULT 	                 20.0
#define DOCSISC_QOS_RT_DRIFT_INTERVAL 	                     0.0
#define DOCSISC_QOS_RT_MAX_POLL_INTERVAL_MULT                1.0

/* Define max number of retransmission attempts.	*/
#define MAX_ATTEMPTS					16

/* Maximum number of priorities.	*/
#define	DOCSISC_PRIORITY_NUMBER			8

/* Time for CM station to process MAP	*/
#define	DOCSISC_CM_PROCESSING_TIME		1E-5

/*	Constants for the Hash table in docsis_support.ex.c, for 	*/			
/*	maximum number of entries and max length of profile name	*/
#define	DOCSISC_MAX_PROFILE_NAME_LENGTH	80
#define	DOCSISC_MAX_PROFILES			30	

/*	Constants for DOCSIS PHS size calculation	*/
#define	DOCSISC_PHS_NOT_ENABLED				0.0
#define	DOCSISC_PHS_INDEX_SIZE				16.0

/*	The size of the string terminating EOL	*/
#define DOCSISC_EOL_SIZE					1

#define DOCSISC_EXTRA_CHARS 				10

/*	Number of default entries of PHS profiles	*/
#define	DOCSISC_DEFAULT_ENTRY_COUNT			1


/* Constants for the default Downstream Channel Profile */
#define	DOCSISC_DEFAULT_DNSTREAM_DATA_RATE	  	38000000	/* 38 Mbps */
#define	DOCSISC_DEFAULT_DNSTREAM_BW 			6000000		/* 6 MHz   */
#define	DOCSISC_DEFAULT_DNSTREAM_CFREQ 			500000000	/* 500 MHz */
#define	DOCSISC_DEFAULT_DNSTREAM_INTERLV_DELAY 	0			/* 0 sec   */


/* Constants for the default Upstream Physical Profile */

/* Physical parameters */
#define	DOCSISC_DEFAULT_UPSTREAM_MODULATION	"QPSK"		/* QPSK modulation */
#define	DOCSISC_DEFAULT_UPSTREAM_DATA_RATE	320000		/* 320kbps */
#define	DOCSISC_DEFAULT_UPSTREAM_BW 		200000		/* 200 kHz */
#define	DOCSISC_DEFAULT_UPSTREAM_CFREQ 		30000000	/* 30 MHz  */

/* QoS parameters */
#define	DOCSISC_DEFAULT_FRAG 				OPC_TRUE		
#define	DOCSISC_DEFAULT_CONC				OPC_TRUE	
#define	DOCSISC_DEFAULT_MIN_FRAG			0

/* Management Messgae Intervals */ 
#define	DOCSISC_DEFAULT_UCD_TIME 			2.0	


/* Constants for the default MAP Profile */
#define	DOCSISC_DEFAULT_MAP_CONST 				OPC_TRUE	/* Specifies whether MAP duration is constant */		
#define	DOCSISC_DEFAULT_MAP_TIME 				0.01		/* MAP inter-arrival time 						*/	
#define	DOCSISC_DEFAULT_USG_TIME 				-1.0		/* USG inter-arrival time 						*/	
#define	DOCSISC_DEFAULT_BACKOFF_START 			0			/* Data backoff start field in MAP				*/	
#define	DOCSISC_DEFAULT_BACKOFF_END 			4			/* Data backoff end field in the MAP			*/	
#define	DOCSISC_DEFAULT_CONTN_SLOTS				32			/* Number of contention slots					*/
#define	DOCSISC_DEFAULT_INIT_MAINT				4			/* Initial maintenance region in slots/sec	*/
#define	DOCSISC_DEFAULT_STN_MAINT				2			/* Station maintenance region in slots/sec	*/
#define	DOCSISC_DEFAULT_SHORT_GRANT				128			/* Short grant limit							*/		
#define	DOCSISC_DEFAULT_LONG_GRANT				10000		/* Maximum payload size							*/ 


/*	Constants for default Physical Media Overhead Profile	*/			
#define	DOCSISC_DEFAULT_PREAMBLE 			48		/* Preamble length in bits		*/
#define	DOCSISC_DEFAULT_FEC_PARITY 			0		/* FEC Error Correction			*/
#define	DOCSISC_DEFAULT_FEC_CODEWORD 		6		/* Codeword length in bytes		*/
#define	DOCSISC_DEFAULT_GUARD_TIME 			32		/* Gurad time in terms of bits  */
#define	DOCSISC_DEFAULT_LAST_CDWRD_SHORTEN	1		/* Shortened last codeword mode */ 

/*	Constant for the maximum number of upstream channels supported */
#define	DOCSISC_MAX_UPSTRM_CH 				8		
 

/*	Constant for the maximum number of downstream channels supported */
#define	DOCSISC_MAX_DOWNSTRM_CH 			2		

#define ADD_PDU_HDR							OPC_TRUE
#define DONT_ADD_PDU_HDR					OPC_FALSE	

#define DOCSISC_PK_FD_INDEX_MAC_CH_INFO		2
#define DOCSISC_PK_FD_INDEX_MAC_HDR			0
#define DOCSISC_PK_FD_INDEX_MAC_DATA		1
#define DOCSISC_PK_FD_INDEX_PDU_HDR			0
#define DOCSISC_PK_FD_INDEX_PDU_DATA		1	
#define DOCSISC_PK_FD_INDEX_PHY_OH			3	

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _DOCSIS_CONSTANTS_H_INCLUDED_ */

