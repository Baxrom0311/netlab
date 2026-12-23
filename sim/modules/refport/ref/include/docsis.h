/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis.h (3501 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis/docsis_attribute_definer.pr.c.
 */
/* docsis.h								*/
/* Definitions of data structures for 	*/
/* DOCSIS model.						*/


/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DOCSIS_H_INCLUDED_
#define _DOCSIS_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include <stdio.h>
#include <stdarg.h>

#if defined (__cplusplus)
extern "C" { 
#endif

/** Service type constants. **/
typedef enum
	{
	DocsisC_QoS_Srvc_Undefined = 0,
	DocsisC_QoS_Srvc_Best_Effort,
	DocsisC_QoS_Srvc_Non_Real_Time_Polling,
	DocsisC_QoS_Srvc_Real_Time_Polling,
	DocsisC_QoS_Srvc_Unslctd_Grant
	} DocsisT_QoS_Srvc;


/* Contention definition.	*/
#define NO_CONTENTION	(DocsisC_QoS_Bitmask_No_Cont_Data | DocsisC_QoS_Bitmask_No_Cont_Req)
	
	
/** Fragmentation policy constants. 	**/
typedef enum
	{
	DocsisC_QoS_Frag_None = 0,
	DocsisC_QoS_Frag_Piggyback,
	DocsisC_QoS_Frag_Multi
	} DocsisT_QoS_Frag;

/* Fragmentation flag constants. */
typedef enum
	{
	DocsisC_Frag_Flag_None = 0,
	DocsisC_Frag_Flag_First,
	DocsisC_Frag_Flag_Last,
	DocsisC_Frag_Flag_Middle
	} DocsisT_Frag_Flag;
	

#define INVALID_TIME 			-1.0

typedef struct
	{
	double		tx_freq;		/* Transmitter frequency.	*/
	double		tx_bw;			/* Transmitter bandwidth.	*/
	double		tx_data_rate;	/* Transmitter data rate.	*/
	} DocsisT_Channel_Info;

/** Structure to hold state variables related to a Downstream Channel **/
/* An array of this structure is dynamically allocated with as many    */
/* array elements as there are downstream channels. The Channel Id is  */
/* then used as index to initialize and access the appropriate state   */
/* variable structure for a downstream channel.				  		   */
typedef struct 
	{
	double 			   	dnstrm_bw;			/* The bandwidth of the downstream channel 					*/
	double 			   	dnstrm_data_rate;	/* The data rate of the downstream channel 					*/
	double 			   	dnstrm_cen_freq;	/* The center freq. of the downstream channel				*/
	double 			   	dnstrm_latency;		/* The interleave latency for the downstream channel 		*/
	
	} DocsisT_Dnstrm_Ch_Sv;


/** Special Addresses			**/
#define DOCSISC_BROADCAST_ADDR      -1
#define DOCSISC_BROADCAST_SID       -1001
#define DOCSISC_MULTICAST_SID       -2000
#define DOCSISC_SID_UNUSED			-1
#define DOCSISC_ALL_CHANNELS  	    -1
#define DOCSISC_CH_ID_UNUSED 	    -2
	
/*********************************************************
* Time fudge factor for bytes_avail calculations based on 
* time_avail. (Floating point error) (DLH)
*********************************************************/
#define	DOCSISC_TIME_AVAIL_OFFSET 0.000000001

/*********************************************************
* Pipeline Stage TDA Extension Definitions
*********************************************************/
#define		TDA_BU_TX_FREQ	OPC_TDA_BU_MAX_INDEX+1
#define		TDA_BU_TX_BW	OPC_TDA_BU_MAX_INDEX+2
#define		TDA_BU_TX_DRATE	OPC_TDA_BU_MAX_INDEX+3
/*
#define		TDA_BU_RX_FREQ	OPC_TDA_BU_MAX_INDEX+4
#define		TDA_BU_RX_BW	OPC_TDA_BU_MAX_INDEX+5
#define		TDA_BU_RX_DRATE	OPC_TDA_BU_MAX_INDEX+6
*/
/*#define DOCSISC_ADDR_UNSET			-999*/

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

	
/* End if for protection against multiple includes. */
#endif /* _DOCSIS_H_INCLUDED_ */

