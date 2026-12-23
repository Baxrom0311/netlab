/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis_frame.h (8017 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis/docsis_attribute_definer.pr.c.
 */
/* docsis_frame.h						*/
/* Definitions of data structures for 	*/
/* DOCSIS frames.						*/


/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DOCSIS_FRAME_H_INCLUDED_
#define _DOCSIS_FRAME_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include <stdio.h>
#include <stdarg.h>
#include <docsis_qos.h>


#if defined (__cplusplus)
extern "C" {
#endif


/* Define the Type/Length/Value (TLV) structure.	*/
typedef struct
	{
	int		type;			/* type				*/
	int		length;			/* length			*/
	double	*value;			/* array of values	*/
	} DocsisT_TLV;

/* array of time/length/values.	*/ 
typedef struct
	{
	DocsisT_TLV*	tlv;		/* TLV array				*/
	int				count;		/* size of the TLV array	*/
	} DocsisT_TLV_Array;

/* Extended Header TLV Definitions.									*/
#define	DocsisC_Frame_EHDR_Unset				OPC_NIL
#define	DocsisC_Param_Undef						-1
#define	DocsisC_RNG_RSP_TLV_Unset				OPC_NIL

	
/** MAC Header		**/

/* FC_PARM Definitions.	These are the various types of MAC frames.	*/
typedef enum
	{
	DocsisC_Frame_Cntrl_Parm_Unset,
	DocsisC_Frame_Cntrl_Parm_Data,
	DocsisC_Frame_Cntrl_Parm_Timing,
	DocsisC_Frame_Cntrl_Parm_Mgmt,
	DocsisC_Frame_Cntrl_Parm_Req,		
	DocsisC_Frame_Cntrl_Parm_Frag,
	DocsisC_Frame_Cntrl_Parm_Concat,
	DocsisC_Frame_Cntrl_Parm_Reserved
	} DocsisT_Frame_Cntrl_Parm;

/* Define MAC header (Figure 6.3 from DOCSIS specs).				*/
/* Only fields which are being used in the sim. model are defined.	*/
typedef struct
	{
	DocsisT_Frame_Cntrl_Parm	fc_param;			/* Frame type.			*/
	int							mac_parm;			/* MAC parameter. 		*/
	                                                /* interpreted depending*/
													/* on frame format.		*/
	int							len_sid;			/* Length or service ID.*/
	                                                /* Length is in bytes.	*/
	DocsisT_TLV_Array*			ehdr_tlv_array;		/* Extended header.		*/
	} DocsisT_MAC_Header;

/* Payload Definitions.									*/
#define	DocsisC_Frame_Payload_Unset				OPC_NIL
#define DocsisC_Mac_Parm_Not_Used				-1
#define DocsisC_Mac_Parm_Data					0
	
/** MAC Management Message Header 		 **/
	
/* MAC management message Type (Table 6-17).			*/
typedef enum
	{
	DocsisC_Mgmt_Msg_Type_Undef = 0,
	DocsisC_Mgmt_Msg_Type_Sync,
	DocsisC_Mgmt_Msg_Type_Ucd,
	DocsisC_Mgmt_Msg_Type_Map,
	DocsisC_Mgmt_Msg_Type_Rng_Req,
	DocsisC_Mgmt_Msg_Type_Rng_Rsp,
	DocsisC_Mgmt_Msg_Type_Req_Req,
	DocsisC_Mgmt_Msg_Type_Req_Rsp,
	DocsisC_Mgmt_Msg_Type_Data		/* Added for sim. efficiency.	*/
	} DocsisT_Mgmt_Msg_Type;

#define	DocsisC_Address_Unset		-1
#define DocsisC_Length_Unset		-1
#define DocsisC_Ch_Unset			-1
	
/* Packet PDU Header (Figure 6.4 in the DOCSIS specifications). 	*/
/* This header is used together with the MAC header in all 			*/
/* management frames.												*/
typedef struct
	{
	int							da;					/* Destination address.		*/
	int							sa;					/* Source address.			*/
	DocsisT_Mgmt_Msg_Type		type;				/* Type of the message.		*/

    /* ch_id is not in the standard but is included here for simulation purpose.*/
	/* Since the channel id is included here, it is not included in the UCD &   */
	/* MAP data structures.														*/ 
	int 						ch_id;				/* Upstream Channel Id   	*/	
	} DocsisT_Mgmt_Msg_Header;

	
/** Extended header type.	**/	
typedef enum
	{
	DocsisC_EH_Type_Null = 0,
	DocsisC_EH_Type_Request,
	DocsisC_EH_Type_Ack_Reqed,
	DocsisC_EH_Type_Frag,
	DocsisC_EH_Type_Req_And_Ack_Reqed = 100
	} DocsisT_EH_Type;
	

/* MAP Message Information 	 **/

/** Types of the MAP  Information Elements.	**/   
typedef enum
	{
	DocsisC_IE_Type_Request = 0,
	DocsisC_IE_Type_Req_Data,
	DocsisC_IE_Type_Maintenance,		
	DocsisC_IE_Type_Station_Maint,		
	DocsisC_IE_Type_Short_Data_Grant,
	DocsisC_IE_Type_Long_Data_Grant,
	DocsisC_IE_Type_Data_Ack,
	DocsisC_IE_Type_Zero_Grant
	} DocsisT_IE_Type;

	
/* This structure holds one informational element (IE) of a MAP.		*/
/* In general, offset is calculated from the beginning of the MAP.		*/
/* In this model, offset is the offset from time 0 and thus 			*/
/* represents the absolute slot time in reference to the CMTS.			*/
/* The ie_length field is a model addition to help determine the end 	*/
/* of the range defined by the IE rather than calculating it based on	*/
/* the next IE. ie_length is in seconds.								*/
typedef struct
	{
	int						sid;		/* Station ID.			*/
	DocsisT_IE_Type			iuc;		/* Interval Usage Code.	*/
	double					offset;		/* Offset.				*/
	double 					ie_length;	/* IE length.			*/
	} DocsisT_Map_IE;

/* Define the structure of MAP		*/
typedef struct
	{
	double					alloc_start_time;	/* MAP start time.				*/
	double					ack_time;			/* Latest time when an upstream	*/
                                                /* frame was processed.			*/
    /* This parm is not in the standard but is put in for the simulation purpose*/
	double					map_time;
	} DocsisT_MAP;

	
/** Type of last codeword encoding.	**/
typedef enum
	{
	DocsisC_Phy_Last_Cdwrd_Fixed_Length,
	DocsisC_Phy_Last_Cdwrd_Shortened_Last
	} DocsisT_Phy_Last_Cdwrd;
	

/** Upstream channel descriptor.	**/
typedef struct
   {
   int 							minislot_size;	   /* specified in terms of number of bytes*/
												   /* that can be transmitted per minislot */ 
   int 							short_grant_limit;
   int							data_backoff_start;
   int							data_backoff_end;
   Boolean						cmts_conc_support;
   Boolean						cmts_frag_support;
   int							min_frag_size;
   int							payload_limit;

   int 							req_preamble;		
   int 							req_FEC_parity;
   int 							req_FEC_codeword;	
   int 							req_guard_time;	
   DocsisT_Phy_Last_Cdwrd		req_last_cdwrd_shorten;
   
   int 							req_data_preamble;		/* length of preamble pattern.	*/
   int 							req_data_FEC_parity;	/* length of FEC parity field*/
   int 							req_data_FEC_codeword;	/* codeword size.			*/
   int 							req_data_guard_time;	/* length of guard time		*/
   DocsisT_Phy_Last_Cdwrd		req_data_last_cdwrd_shorten;	/* specifies whether	*/ 
                                                        /* the last codeword can be 	*/
                                                        /* shortened.*/

   int 							short_data_preamble;
   int 							short_data_FEC_parity;
   int 							short_data_FEC_codeword;
   int 							short_data_guard_time;
   DocsisT_Phy_Last_Cdwrd 		short_data_last_cdwrd_shorten;

   int 							long_data_preamble;
   int 							long_data_FEC_parity;
   int 							long_data_FEC_codeword; 
   int 							long_data_guard_time;
   DocsisT_Phy_Last_Cdwrd		long_data_last_cdwrd_shorten;

   /* The following lists are stored here for efficiency.	*/
  
   List*	lst_req_data;		/* List of IEs for request/data.	 */
   List*	lst_maint;			/* List of maintenece IEs.	 */
   List*	lst_short;			/* List of short data grants IEs.	 */
   List*	lst_long;			/* List of Lond data grants IEs.	 */
   List*	lst_data_ack;		/* List of data ACk IEs.	 */
   List*	lst_pending;		/* List of pending grants IEs.	 */

   double	cmts_rx_freq;		/* CMTS receiver frequency.		*/
   double	cmts_tx_freq;		/* CMTS transmitter frequency.	*/
   double	cmts_rx_data_rate;	/* CMTS receiver data rate.		*/
   double	cmts_tx_data_rate;	/* CMTS transmitter data rate.	*/
   double	cmts_rx_bw;			/* CMTS receiver bandwidth.		*/
   double	cmts_tx_bw;			/* CMTS transmitter bandwdth.	*/

   double   latency;            /* Interleave delay on CMTS.    */
   } DocsisT_Ucd;

typedef struct 
	{
    DocsisT_Ucd* ucd;			/* UCD information passed by cm to cm_mac 		*/ 
	int			 ch_id;			/* Channel Id information passed by cm to cm_mac */
	} DocsisT_Ucd_ChId;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _DOCSIS_FRAME_H_INCLUDED_ */
