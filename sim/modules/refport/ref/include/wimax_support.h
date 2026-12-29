/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/wimax_support.h (152026 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of wimax_attribute_definer, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* wimax.h: Header file for the WiMax model. */

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Prevent multiple includes. */
#ifndef		HEADER_FILE_wimax_h
#define		HEADER_FILE_wimax_h

/* Declare header files.	*/
#include <prg_bin_hash.h>
#include <oms_buffer.h>
#include <oms_buffer_pk.h>
#include <oms_dist_support.h>
#include <oms_pr.h>
#include "oms_dim_stat_support.h"
#include "bridge_header.h"
#include <ip_support.h>
#include "harq_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

#include <math.h>

/* Define the efficiency levels.			*/
#define WIMAXC_EFFICIENCY_ENABLED			0
#define WIMAXC_FRAME_ENABLED				1
#define WIMAXC_PHY_ENABLED					2
#define WIMAXc_MOBILITY_RANGING_ENABLED		3 

#define global_efficiency_on		(global_efficiency_level == WIMAXC_EFFICIENCY_ENABLED)
#define global_efficiency_frame		(global_efficiency_level == WIMAXC_FRAME_ENABLED)
#define global_efficiency_phy		(global_efficiency_level == WIMAXC_PHY_ENABLED)
#define global_efficiency_mobility_ranging	(global_efficiency_level == WIMAXc_MOBILITY_RANGING_ENABLED)
#define global_efficiency_less_than_phy		(global_efficiency_level < WIMAXC_PHY_ENABLED)
#define global_efficiency_phy_or_more		(global_efficiency_level >= WIMAXC_PHY_ENABLED)
	
/* Define the index for MAC input streams.	*/
#define WIMAX_MAX_FROM_HIGHER_LAYER	1
#define WIMAX_MAX_FROM_PHY_LAYER	0

/* Define constants for checking the flag  */
/* that tells where a Wimax MAC is playing */
/* BS or SS role. 						   */
#define WIMAX_SS_ROLE		OPC_FALSE
#define	WIMAX_BS_ROLE		OPC_TRUE

/* Define values for flag inside Wimax */
/* packets. 						   */
#define WIMAX_CONTROL_PACKET  0
#define WIMAX_DATA_PACKET	  1

/* Define a hard-wired sensitivity threhold	(dBm). */
/* Later, this may be converted to an attribute.    */
#define WIMAXC_SENSITIVITY_THRESHOLD	-200

/* Determine the values for "Header Type" field */
/* of the 802.16 Standard MAC headers. 			*/
#define WIMAX_HT_GENERIC 0
#define WIMAX_HT_BW_REQ  1

/* Define the various subheader types.			*/
#define WIMAXC_SUBHEADER_TYPE_NOT_SET			0x00
#define WIMAXC_GRANT_MGMT_SUBHEADER_TYPE		0x01
#define WIMAXC_PACKING_SUBHEADER_TYPE			0x02
#define WIMAXC_FRAGMENTATION_SUBHEADER_TYPE		0x04
#define WIMAXC_EXTENDED_SUBHEADER_TYPE			0x08
#define WIMAXC_ARQ_FEEDBACK_SUBHEADER_TYPE		0x016
#define WIMAXC_MESH_SUBHEADER_TYPE				0x032

/* Define values for types of control packets  	*/
/* These values correspond to the encoding of  	*/
/* the "Management Message Type" field in the 	*/
/* 802.16 Standard 							   	*/
#define WIMAX_MGMT_NONE		-100
#define WIMAX_MGMT_UL_MAP	3
#define WIMAX_MGMT_RNG_REQ  4
#define WIMAX_MGMT_RNG_RSP  5
#define WIMAX_MGMT_DSA_REQ	11
#define WIMAX_MGMT_DSA_RSP	12
#define WIMAX_MGMT_CDMA		13
#define WIMAX_MGMT_CQICH    14

/* Use encap flag to efficiently single out CDMA */
/* codes inside the WiMAX PHY pipelines. 		 */
#define WIMAXC_CDMA_ENCAP_FLAG_INDEX 30

/* Define the offsets for constructing CDMA */
/* Alloc IE for fast lookup in the MAP hash.*/
#define WIMAXC_CDMA_IE_OFFSET0     9 
#define WIMAXC_CDMA_IE_OFFSET1    18
#define WIMAXC_CDMA_IE_OFFSET2    24


#define WIMAXC_INC_BW_REQ_MAX_SIZE_BYTES	65535
#define WIMAXC_AGG_BW_REQ_MAX_SIZE_BYTES	524287 

typedef enum WimaxT_Bw_Req_Type
	{
	WimaxC_Bw_Req_Incremental_Type	= 0x0,
	WimaxC_Bw_Req_Aggregate_Type	= 0x1		
	} WimaxT_Bw_Req_Type;

#define wimax_mac_req_max_size(_req_type)	((_req_type == WimaxC_Bw_Req_Incremental_Type)? WIMAXC_INC_BW_REQ_MAX_SIZE_BYTES:WIMAXC_AGG_BW_REQ_MAX_SIZE_BYTES) 

/* Define the number of CDMA BWR codes that */
/* can be sent in one slot                  */
#define WIMAXC_CDMA_BWR_CODES_PER_SLOT 1

/* define CQI Purpose                       */
typedef enum WimaxT_CQI_Purpose
    {
	WimaxC_CQI_Purpose_None,
	WimaxC_CQI_Purpose_CINR_Feedback
	} WimaxT_CQI_Purpose;

typedef enum WimaxT_Mac_Mgmt_Msg_Type
	{
	WimaxC_Mac_Mgmt_None			=-100,
	WimaxC_Mac_Mgmt_Ul_Map			= 3,
	WimaxC_Mac_Mgmt_Rng_Req,
	WimaxC_Mac_Mgmt_Rng_Rsp,
	WimaxC_Mac_Mgmt_Dsa_Req			= 11,
	WimaxC_Mac_Mgmt_Dsa_Rsp,
	WimaxC_Mac_Mgmt_Cdma,
	WimaxC_Mac_Mgmt_Arq_Feedback	= 33,
	WimaxC_Mac_Mgmt_Arq_Discard,
	WimaxC_Mac_Mgmt_Arq_Reset,
	WimaxC_Mac_Mgmt_Mob_Nbr_Adv		= 53,
	WimaxC_Mac_Mgmt_Mob_Scn_Req,	
	WimaxC_Mac_Mgmt_Mob_Scn_Rsp,	
	WimaxC_Mac_Mgmt_Mob_Msho_Req	= 57,
	WimaxC_Mac_Mgmt_Mob_Bsho_Rsp,	
	WimaxC_Mac_Mgmt_Mob_Ho_Ind		
	} WimaxT_Mac_Mgmt_Msg_Type;

/* Define values for the Confirmation Code (CC) */
/* field of the DSA-RSP packets. The CC field   */
/* of the DSA packet contains the results of    */
/* admission control. Not all encodings of this */
/* field defined in the Standard are used in    */
/* the model. 									*/
#define WIMAX_DSA_RSP_CC_ADMIT	0
#define WIMAX_DSA_RSP_CC_REJECT 1


/* Define a special SFID, used only for the    */
/* the default connections. There will be      */
/* one default connection on the UL and one    */
/* default connection on the DL for each SS.   */
/* Default connections are used in conjunction */
/* with "match all" classifiers, in order to   */
/* catch and deliver traffic that does not     */
/* otherwise match any attribute-defined       */
/* classifiers. 							   */	
#define WIMAX_SFID_DEFAULT_UL	-1
#define WIMAX_SFID_DEFAULT_DL  	-2

/* Define a special SFID, used only for the 	*/
/* broadcast connections. There is one broadcast*/
/* connection from the BS leading to all the SS.*/
/* And there is one broadcast connection from   */
/* each SS leading to the BS (in this case, the */
/* connection from the SS to the BS is not 		*/
/* different from a plain unicast connection,   */
/* but it is called broadcast by virtue of its  */
/* carrying broadcast traffic from SS to BS.   	*/
#define WIMAX_SFID_BCAST_UL 	-3
#define WIMAX_SFID_BCAST_DL		-4 

#define WIMAX_SFID_CONTROL_BCAST_DL		-5 

/* Define a special SFID, used only for Initial ranging */
#define WIMAX_SFID_INITIAL_RNG	0

/* Define a special SFID, used only for CQICH   */
#define WIMAX_SFID_CQICH    	-121

#define WIMAX_SFID_CDMA_BWR     -91

/* Define a string used to denote the */
/* service class matched to the 	  */
/* default classifier. 				  */
#define WIMAX_SERVICE_CLASS_DEFAULT	  	"System Default"

/* Define a string used to denote the */
/* service class matched to a broad-  */
/* cast connection. 				  */
#define WIMAX_SERVICE_CLASS_BROADCAST 		"Broadcast"

#define WIMAX_SERVICE_CLASS_BROADCAST_CONTROL 		"Broadcast (Control)"

/* Define a string used to denote the */
/* service class used in initial ranging */
#define WIMAX_SERVICE_CLASS_INITIAL_RNG		"Initial Ranging"

/* Define a string used to denote the */
/* service class underlying Basic CID.*/
#define WIMAX_SERVICE_CLASS_BASIC_CID		"Basic CID"

/* Define a string used to denote the */
/* service class used in CQICH        */
#define WIMAX_SERVICE_CLASS_CQICH   		"CQI Feedback"

#define WIMAX_SERVICE_CLASS_CDMA_BWR        "CDMA BWR"

/* Define special integer value to serve as ids 	*/
/* for service classes that are not user-defined.	*/
/* In order to respect the one-to-one mapping       */
/* between the class_id's and the class strings,    */
/* we pre-assign fixed class ids to all the non-    */
/* user defined classes - such that these class ids */
/* do not clash with any class ids subsequently     */
/* produced for the user-defined classes. 			*/
#define WIMAX_CLASS_ID_DEFAULT 	-1
#define WIMAX_CLASS_ID_BCAST    -2
#define WIMAX_CLASS_ID_IRNG		-3
#define WIMAX_CLASS_ID_BCID		-4
#define WIMAX_CLASS_ID_CQICH	-5

/* Define a special class id "unused" for flows */
/* to which the class id is irrelevant. These   */
/* are in general control flows that do not     */
/* require classification of higher layer pks.  */
#define WIMAX_CLASS_ID_UNUSED	-100

/* Define value for disabling the idle time  */
/* feature, the equivalent of infinite idle  */
/* time. 									 */
#define WIMAX_IDLE_TIME_INFINITE 	-1

/* Define a value of default for Unsolicited */
/* Poll Interval attribute. 				 */
#define WIMAX_POLL_INTERVAL_DEFAULT		-2.0

/* Define the ratio of unsolicited poll rate */
/* to estimated packets/second rate, for a   */
/* default setting of Unsolicited Poll Interval */
/* attribute. 								 */
/* When efficiency mode is used and estimated*/
/* ratio of 8 is used since not BW request 	 */
/* aggregation is supported in that case.	 */
#define WIMAX_DEFAULT_POLL_TO_PACKET_RATIO (global_efficiency_on?8:1)

/* Define maximum acceptable ratio between   */
/* unsolicited poll rate and estimated       */
/* packets/second rate. This is designed as  */
/* a protection against having an overly     */
/* aggressive polling rate that results in   */
/* too much overhead and possibly in denying */
/* other reasonable requests for admission.  */
/* Exceeding the maximum ratio results in a  */
/* a log and in overwriting the offending    */
/* ratio with a default setting. 			 */
/* This constant is applicable only to rtPS, */
/* nrtPS service flows. 					 */
#define WIMAX_MAX_POLL_TO_PACKET_RATIO	25

/* Define minimum acceptable ratio of polls  */
/* to packets. Polling rates might be a      */
/* severe limiting factor in a connection's  */
/* ability to scale up to rates configured   */
/* in its service class. We need to ensure   */
/* that Unsolicited Poll Interval setting    */
/* is consistent with those rates. 			 */
/* A ratio lower than the minimum ratio is   */
/* overwritten with a default setting and a  */
/* log entry is written to notify user.      */
/* This constant is applicable only to rtPS, */
/* nrtPS service flows. 					 */
#define WIMAX_MIN_POLL_TO_PACKET_RATIO  1

/* Each BS assigns consecutive numbers to    */
/* consecutive frames, with wrap-around the  */
/* interval 0 to 2^24 -1. We macro 2^24 next.*/
#define WIMAXC_MAX_FRAME_NUMBER  16777216

/* The MAC header is 6-byte long */
#define MAC_HEADER_SIZE_BYTES	 6
#define MAC_HEADER_SIZE_BITS	48

/* MAC subheaders sizes.					*/
#define	WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BYTES	2
#define	WIMAXC_MAC_SUBHEADER_FRAG_ARQ_SIZE_BITS		16
#define	WIMAXC_MAC_SUBHEADER_FRAG_SIZE_BYTES		1
#define	WIMAXC_MAC_SUBHEADER_FRAG_SIZE_BITS			8

#define WIMAXC_MAC_CRC32_OVERHEAD_BYTES				4
#define WIMAXC_MAC_CRC32_OVERHEAD_BITS				32

#define wimax_service_flow_crc_overhead_bits_get(_service_flow_ptr) ((_service_flow_ptr->crc_overhead_enabled)?WIMAXC_MAC_CRC32_OVERHEAD_BITS:0)
#define wimax_service_flow_crc_overhead_bytes_get(_service_flow_ptr) ((_service_flow_ptr->crc_overhead_enabled)?WIMAXC_MAC_CRC32_OVERHEAD_BYTES:0)

#define WIMAXC_MAC_MIN_FRAGMENT_SIZE_BYTES			1

#define	WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BYTES	3
#define	WIMAXC_MAC_SUBHEADER_PACK_ARQ_SIZE_BITS		24
#define	WIMAXC_MAC_SUBHEADER_PACK_SIZE_BYTES		2
#define	WIMAXC_MAC_SUBHEADER_PACK_SIZE_BITS			16

#define WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BITS	16
#define WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BYTES	2

#define wimax_ertps_conn_minimum_allocation_bits_get(_service_flow_ptr) 	MAC_HEADER_SIZE_BITS + wimax_service_flow_crc_overhead_bits_get(_service_flow_ptr) + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BITS
#define wimax_ertps_conn_minimum_allocation_bytes_get(_service_flow_ptr) 	MAC_HEADER_SIZE_BYTES + wimax_service_flow_crc_overhead_bytes_get(_service_flow_ptr) + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BYTES

/* For non-ARQ connections, we model the 	*/
/* non-extended (NE) versions of the  		*/
/* fragmentation and packing subheaders.	*/
/* Extended versions may be introduced too  */
/* as long as we read an attribute that     */
/* switches between the two. 				*/
#define MAC_NE_FRAG_SUBHEADER_BYTES 	1
#define MAC_NE_FRAG_SUBHEADER_BITS		8
#define MAC_NE_PACK_SUBHEADER_BYTES 	2
#define MAC_NE_PACK_SUBHEADER_BITS	   16

/* Values of fragmentation and packing sub-	*/
/* headers for the ARQ connections. 		*/
#define MAC_ARQ_FRAG_SUBHEADER_BYTES	2
#define MAC_ARQ_PACK_SUBHEADER_BYTES	3

#define MICROSECONDS_TO_ONE_SECOND 	1000000
#define MILLISECONDS_TO_ONE_SECOND 	1000
#define MICROSECONDS_TO_ONE_MILLI  	1000
#define MILLIWATTS_TO_ONE_WATT		1000.0

/* Number of bits per symbol for each 		*/
/* modulation scheme.						*/
#define WIMAXC_BPSK_BITS_PER_SYMBOL			1
#define WIMAXC_QPSK_BITS_PER_SYMBOL			2
#define WIMAXC_16QAM_BITS_PER_SYMBOL		4
#define WIMAXC_64QAM_BITS_PER_SYMBOL		6

/* Ratio for each coding scheme.			*/
#define WIMAXC_CODING_RATE_RATIO_1_2					0.5
#define WIMAXC_CODING_RATE_RATIO_2_3					0.6666667
#define WIMAXC_CODING_RATE_RATIO_3_4					0.75
#define WIMAXC_CODING_RATE_RATIO_1_1					1
#define WIMAXC_CODING_RATE_RATIO_1_2_REPETITION_2		0.25
#define WIMAXC_CODING_RATE_RATIO_1_2_REPETITION_4		0.125
#define WIMAXC_CODING_RATE_RATIO_1_2_REPETITION_6		0.0833333
#define WIMAXC_CODING_RATE_RATIO_3_4_REPETITION_2		0.375
#define WIMAXC_CODING_RATE_RATIO_3_4_REPETITION_4		0.1875
#define WIMAXC_CODING_RATE_RATIO_3_4_REPETITION_6		0.125

/* Repetition coding factors.				*/
#define NO_REPETITION		1
#define REPETITION_2		2
#define REPETITION_4		4
#define REPETITION_6		6

/* Define Modulation and coding pairs       */
#define WIMAXC_MOD_CODING_ADAPTIVE          			 0
#define WIMAXC_MOD_QPSK_CODING_RATIO_1_2   				 1
#define WIMAXC_MOD_QPSK_CODING_RATIO_3_4   			 	 2
#define WIMAXC_MOD_16QAM_CODING_RATIO_1_2   			 3
#define WIMAXC_MOD_16QAM_CODING_RATIO_3_4   			 4
#define WIMAXC_MOD_64QAM_CODING_RATIO_1_2   			 5
#define WIMAXC_MOD_64QAM_CODING_RATIO_2_3  				 6
#define WIMAXC_MOD_64QAM_CODING_RATIO_3_4  				 7
#define WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_2    8
#define WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_2    9
#define WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_4    10
#define WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_4    11
#define WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_6    12
#define WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_6    13

/* Define the case where BS accepts the CQI */
/* Period from the SS                       */
#define WIMAXC_BS_ACCEPT_SS_CQI_PERIOD      -1

/* Define the max number of CQICH offset    */
/* and the values that the array can take   */
#define WIMAXC_MAX_CQI_OFFSET               8
#define WIMAXC_CQI_OFFSET_INVALID           -1
#define WIMAXC_CQI_OFFSET_OCCUPIED          1
#define WIMAXC_CQI_OFFSET_UNOCCUPIED        0

/* Define success/failure types */
/* for the bandwidth requests.  */
#define WIMAX_BW_REQ_FAILURE	0
#define WIMAX_BW_REQ_SUCCESS	1

/* Define special values for CID and MAC address types */
#define WIMAX_CID_INVALID					-1
#define WIMAX_CID_BCAST_ALL					-2
#define WIMAX_CID_INITIAL_RNG				 0
#define WIMAX_CID_BCAST_CONTROL				-30
#define WIMAX_CID_FAST_FEEDBACK             -10
#define WIMAX_CID_CDMA_BWR                  -41

/* Define an invalid setting for CDMA codes */
#define WIMAXC_CDMA_CODE_INVALID			-1

/* Define the size of RNG-REQ packet in bits.*/
/* This is needed for dimensioning the CDMA  */
/* Alloc IE. 								 */
#define WIMAXC_RNG_REQ_SIZE_BITS			184

/* Define the size of BW-REQ packet in bits. */
/* This is needed for dimensioning the CDMA  */
/* Alloc IE. 								 */
#define WIMAXC_BW_REQ_SIZE_BITS			     48

/* Make sure the MAC_INVALID is not -1, which is reserved for MAC_BROADCAST elsewhere */
#define WIMAX_MAC_INVALID   				-2
#define WIMAX_STRM_INDEX_INVALID			-1
#define WIMAXC_TIME_INVALID					-1
#define WIMAXC_PERMBASE_INVALID				-1

/* Define a value to mark a MAC packet */
/* delivery as not being currently     */
/* pending.							   */
#define WIMAX_NO_DELIVERY_PENDING 	-1

/* Define a value to assign to a time  */
/* variable that records the time of   */
/* the last attempt at admission.      */
#define WIMAX_NO_PREVIOUS_TIME		-1.0

/* Define values that provide upper bounds */
/* for the scalability of our model. 	   */
#define WIMAX_MAX_CLASSIFIERS_NUMBER	16

/* Maximum number of perennial overhead items 	*/
/* in a subframe (UL, DL). Perennial overhead 	*/
/* refers to allocations that occur in the same	*/
/* size on every frame. Most often, these alloc.*/
/* also occur at the same coordinates on every  */
/* frame. Example: initial and handover ranging */
/* area in OFDMA UL subframe. 					*/
#define WIMAX_MAX_PERENNIAL_NUMBER		10

#define WIMAXC_MAX_CDMA_NUMBER			256

/* we need to define max service flows per SS and multiply by the number of SS */
#define WIMAX_MAX_SERVICE_FLOWS 		1000

#define WIMAXC_MAX_REQUEST_SIZE			OmsC_Buffer_Infinite
#define WIMAXC_MAX_REQUEST_NUMBER		OmsC_Buffer_Infinite
#define WIMAXC_MAX_REQUEST_SIZE_BE		OmsC_Buffer_Infinite
#define WIMAXC_MAX_REQUEST_NUMBER_BE	OmsC_Buffer_Infinite
#define WIMAXC_MAX_REQUEST_SIZE_PS		OmsC_Buffer_Infinite
#define WIMAXC_MAX_REQUEST_NUMBER_PS	OmsC_Buffer_Infinite

#define WIMAXC_MAX_SIZE_IN_PK			OmsC_Buffer_Infinite
#define WIMAXC_MAX_SIZE_IN_BYTES		OmsC_Buffer_Infinite
#define WIMAXC_MAX_SIZE_IN_BITS			Omsc_Buffer_Infinite

#define WIMAXC_Q_INDEX_NONE				-1
#define	WIMAXC_Q_INDEX_FIRST			0

#define	WIMAXC_SCHED_GRANT_SVC_ENDS		5000
#define WIMAXC_GRANT_ARRIVAL			6000

/* Define the size of fast feedback slots             */
#define WIMAXC_OFDMA_FAST_FEEDBACK_SLOT_X       3
#define WIMAXC_OFDMA_FAST_FEEDBACK_SLOT_Y       1

/* Define the size of contention slots. One slot is a */
/* transmission opportunity of one message inside the */
/* contention area. The contention area is slotted,   */
/* with the shape of the slot depending on the PHY    */
/* type, i.e. whether Single Carrier (SC) or OFDMA.   */
/* For OFDMA, the slot's X-units are symbols, Y-units */
/* are subchannels. For SC, the slot's X-units are    */
/* symbols and there are no Y-units.                  */
#define WIMAXC_OFDMA_CONTEND_SLOT_IRNG_X		2  
#define WIMAXC_OFDMA_CONTEND_SLOT_IRNG_Y		6
#define WIMAXC_OFDMA_CONTEND_SLOT_BWR_X			1
#define WIMAXC_OFDMA_CONTEND_SLOT_BWR_Y			6
#define WIMAXC_OFDMA_CONTEND_SLOT_PRNG_X		1
#define WIMAXC_OFDMA_CONTEND_SLOT_PRNG_Y		6

/* For SC, the initial ranging slot is the size of a  	*/
/* typical RNG-REQ in bits (or symbols, since QPSK1/2 	*/
/* is assumed). The bandwidth request slot is the size	*/
/* of a MAC header in bits (or symbols, since QPSK 1/2	*/
/* is assumed).											*/
#define WIMAXC_SC_CONTEND_SLOT_IRNG			   208
#define WIMAXC_SC_CONTEND_SLOT_BWR				48 

/* Define the minimum and maximum backoff */
/* for bandwidth requests (in slots equal */
/* with the transmission time of one bw.  */
/* request)								  */
#define WIMAXC_BACKOFF_START	4
#define WIMAXC_BACKOFF_END		256
/* Define a special value for setting the */
/* the number of backoff slots to induce  */
/* the ranging queue to ignore tx. opps.  */
#define WIMAXC_BACKOFF_FROZEN   -100

/* Define the size of FCH, which contains	*/
/* DLFP, with 4-repetition in symbols.		*/
#define	WIMAXC_FCH_DLFP_SIZE	192	/* symbols	*/

/* Define MAP header sizes in bits.			*/
/* header sizes are derived for compressed MAP - sections 8.4.5.6.1 and 8.4.5.6.2, tables 305 and 306 of 2004 and 2005-e standards.	*/
#define	WIMAXC_DL_MAP_HEADER_SIZE	88	/* bits */
#define	WIMAXC_UL_MAP_HEADER_SIZE	48	/* bits */

/* Define the different sizes (in bits) of */
/* the IEs. This is needed to evaluate the */
/* the size of the MAP control packets.    */
/**************** SC IE sizes ***************/
#define WIMAXC_IE_SC_UL_DATA_SIZE			36
#define WIMAXC_IE_SC_DL_DATA_SIZE			32
#define WIMAXC_IE_SC_UL_CONTENTION_SIZE		32 
/**************** OFDMA IE sizes ************/
#define WIMAXC_IE_OFDMA_UL_DATA_SIZE		56
#define WIMAXC_IE_OFDMA_DL_DATA_SIZE		36
#define WIMAXC_IE_OFDMA_UL_CONTENTION_SIZE	56
#define WIMAXC_IE_OFDMA_FAST_FEEDBACK_SIZE  32
#define WIMAXC_IE_OFDMA_CQICH_SIZE          40

/*************HARQ IE sizes: HARQ IE has a constant part and a subburst part*************/
/* The formula for overall burst = const + n(subburst). For simplicity, we have assumed	*/
/* only 1 level of hierarchy. However there are at least 2 hierarchical levels.			*/	
/* The sizes below reflect only chase combining mode. Also following are assumed:		*/
/* 1) RCID IE size = 16 at its maximum.													*/
/* 2) UL chase subburst IE: Dedicated UL control indicator = 0. (8.4.5.4.24 table 302k)	*/
/* 3) DL Chase subburst IE: subburst DIUC indicator = 1 (8.4.5.3.21 table 286m) 		*/
/* 4) DL Chase subburst IE: Dedicated DL control indicator  = 0. Same table as above.	*/
#define WIMAXC_IE_OFDMA_DL_HARQ_CONST_BURST_SIZE 	72
#define	WIMAXC_IE_OFDMA_DL_HARQ_SUBBURST_SIZE		36
#define WIMAXC_IE_OFDMA_UL_HARQ_CONST_BURST_SIZE 	36
#define	WIMAXC_IE_OFDMA_UL_HARQ_SUBBURST_SIZE		40

/* Define the zone switch IE size in bits   */
#define WIMAXC_DL_MAP_ZONE_SWITCH_IE_SIZE 40  /* bits */

/* Define quantums in symbol durations for	*/
/* different Usage Modes.					*/
#define	WIMAXC_PUSC_UL_QUANTUM_SYMBOLS	3
#define	WIMAXC_PUSC_DL_QUANTUM_SYMBOLS	2
#define	WIMAXC_FUSC_DL_QUANTUM_SYMBOLS	1

/* Invalid timestamp for channel measurements */
#define WIMAXC_TIMESTAMP_INVALID -100.1

#define WIMAXC_MEASUREMENTS_CODE	17

/* Code to notify BS out-of-band about SS disconnection */
#define WIMAXC_SS_DISCONNECT_CODE	33

#define WIMAXC_SS_HANDOVER_CONNECT_CODE   59

/* Traces of global visibility */
#define WIMAX_TRACE_FULL				op_prg_odb_ltrace_active("wimax_full")
#define WIMAX_TRACE_SF_SETUP			op_prg_odb_ltrace_active("wimax_sf_setup")
#define WIMAX_TRACE_SS_ASSOC			op_prg_odb_ltrace_active("wimax_ss_assoc")
#define WIMAX_TRACE_DSA					op_prg_odb_ltrace_active("wimax_dsa")
#define WIMAX_TRACE_ADMISSION_CONTROL	op_prg_odb_ltrace_active("wimax_admission_control")
#define WIMAX_TRACE_POLLING				op_prg_odb_ltrace_active("wimax_polling")
#define WIMAX_TRACE_TALLY				op_prg_odb_ltrace_active ("wimax_tally")
#define WIMAX_TRACE_UGS					op_prg_odb_ltrace_active("wimax_ugs")
#define WIMAX_TRACE_CONTENTION			op_prg_odb_ltrace_active ("wimax_contention")
#define WIMAX_TRACE_BROADCAST			op_prg_odb_ltrace_active ("wimax_broadcast")

#define WIMAX_TRACE_DATA				op_prg_odb_ltrace_active("wimax_data")
#define WIMAX_TRACE_MAP					op_prg_odb_ltrace_active("wimax_map")
#define WIMAX_TRACE_MAP_BRIEF			op_prg_odb_ltrace_active("wimax_map_brief")
#define WIMAX_TRACE_MAP_DETAILED		op_prg_odb_ltrace_active("wimax_map_detailed")
#define WIMAX_TRACE_MAP_OVERHEAD		op_prg_odb_ltrace_active("wimax_map_overhead") 
#define WIMAX_TRACE_MAP_SNAKING			op_prg_odb_ltrace_active("wimax_map_snaking")

/* HARQ traces.									*/
#define	WIMAX_TRACE_HARQ_INIT			op_prg_odb_ltrace_active("wimax_harq_init")
#define WIMAX_TRACE_HARQ_BW_REQ			op_prg_odb_ltrace_active("wimax_harq_bw_req")

#define WIMAX_TRACE_RNG					op_prg_odb_ltrace_active ("wimax_rng")
#define WIMAX_TRACE_RNG_BS_SELECT		op_prg_odb_ltrace_active ("wimax_rng_bs_select")
#define WIMAX_TRACE_BCID				op_prg_odb_ltrace_active ("wimax_bcid")

#define WIMAX_TRACE_AMC                 op_prg_odb_ltrace_active ("wimax_amc")
#define WIMAX_TRACE_CQI                 op_prg_odb_ltrace_active ("wimax_cqi")

/* Number of schduling types.			*/
#define WIMAXC_SCHED_TYPES_NUMBER	5
#define	WIMAXC_INVALID_VALUE		-1

/* Define an invalid value to be set against  	*/
/* Maximum Latency attribute for those service 	*/
/* classes where the attribute is not used. 	*/
#define WIMAXC_INVALID_LATENCY		0.0

#define WIMAXC_ARQ_BLOCK_LIFETIME_TIMER_EXPIRES		3000

/* Segmentation buffer flush time interval.	*/
#define WIMAXC_SAR_BUFFER_FLUSH_TIME_INTERVAL		20

/* Specify a fixed proportion of the total tx power for the initial tx power at the SS. */
/* When we start ranging, instead of following equation (10) of section 6.3.9.5 of the  */
/* Standard, we use a fixed proportion of the total tx power to be the initial power. 	*/
#define WIMAXC_INITIAL_POWER_PROPORTION				0.5

#define wimax_data_buffer_parent_pool_get(_data_plane_ptr)			(_data_plane_ptr->parent_data_buffer_pool_handle)
#define wimax_data_buffer_subpool_get(_data_plane_ptr, _sched_type)	(_data_plane_ptr->data_buffer_subpool_handle[_sched_type])

#define wimax_sup_conn_arq_enabled(_service_flow_ptr)				(_service_flow_ptr->arq_params_ptr != OPC_NIL ? OPC_TRUE : OPC_FALSE)		
#define wimax_sup_tx_arq_enabled(_sq_elem_ptr)						(_sq_elem_ptr->arq_tx_module_data_ptr != OPC_NIL ? OPC_TRUE : OPC_FALSE)
#define wimax_sup_rx_arq_enabled(_rx_conn_elem_ptr)					(_rx_conn_elem_ptr->arq_rx_module_data_ptr != OPC_NIL ? OPC_TRUE : OPC_FALSE)
#define wimax_sup_rx_arq_in_seq_enabled(_rx_conn_elem_ptr)					(_rx_conn_elem_ptr->arq_rx_module_data_ptr->arq_params_ptr->in_sequence_delivery_enabled)

#define wimax_sup_arq_next_sdu_bwr_info_get(_sq_elem_ptr)			(&(_sq_elem_ptr->arq_tx_module_data_ptr->next_sdu_bwr_info))
#define wimax_sup_arq_next_sdu_bwg_info_get(_sq_elem_ptr)			(&(_sq_elem_ptr->arq_tx_module_data_ptr->next_sdu_bwg_info))

#define wimax_sup_arq_tx_module_data_get_from_sq(_sq_elem_ptr)		(_sq_elem_ptr->arq_tx_module_data_ptr)

#define wimax_sup_conn_frag_pack_enabled(_service_flow_ptr)			(_service_flow_ptr->frag_pack_enabled)
#define wimax_sup_tx_frag_pack_enabled(_sq_elem_ptr)				(_sq_elem_ptr->service_flow_ptr->frag_pack_enabled)
#define wimax_sup_rx_frag_pack_enabled(_rx_conn_elem_ptr)			(_rx_conn_elem_ptr->service_flow_ptr->frag_pack_enabled)

#define wimax_sup_seg_buffer_size_get(_seg_buf_ptr)				(_seg_buf_ptr->rem_size)
#define wimax_sup_mux_conn_get(_mux_ptr,_cid)					(prg_bin_hash_table_item_get (_mux_ptr->per_cid_index_hashtbl_ptr, &(_cid))) 
#define wimax_sup_mux_conn_remove(_mux_ptr,_cid)				((WimaxT_Shaper_Queue_Elem*) prg_bin_hash_table_item_remove (_mux_ptr->per_cid_index_hashtbl_ptr, &(_cid))) 
#define wimax_sup_mux_conn_insert(_mux_ptr,_cid, _sq_elem_ptr, _old_sq_elem_ptr)	(prg_bin_hash_table_item_insert (_mux_ptr->per_cid_index_hashtbl_ptr, &(_cid), _sq_elem_ptr, &(_old_sq_elem_ptr)))

#define wimax_sup_demux_conn_get(_demux_ptr,_cid)				(prg_bin_hash_table_item_get (_demux_ptr->per_cid_index_hashtbl_ptr, &(_cid))) 
#define wimax_sup_demux_conn_remove(_demux_ptr,_cid)				((WimaxT_Receiver_Conn_Element*) prg_bin_hash_table_item_remove (_demux_ptr->per_cid_index_hashtbl_ptr, &(_cid))) 
#define wimax_sup_demux_conn_insert(_demux_ptr,_cid, _rx_conn_elem_ptr, _old_rx_conn_elem_ptr)	(prg_bin_hash_table_item_insert (_demux_ptr->per_cid_index_hashtbl_ptr, &(_cid), _rx_conn_elem_ptr, &(_old_rx_conn_elem_ptr)))
	
/* ertPS Definitions.									*/
#define wimax_sup_connection_is_ertps(_service_flow_ptr)		(_service_flow_ptr->params_ptr->scheduling_type == WimaxC_ertPS)


/* Constants for header and subheader overheads.		*/	
	
typedef Boolean			WimaxT_Mac_Role; 
typedef int				WimaxT_SFID; 
typedef int				WimaxT_CID;
typedef OpT_Int64		WimaxT_MAC_Address; 


typedef WimaxT_MAC_Address	WimaxT_BS_ID; 

/* Type used in managing the re-use of Basic CIDs. */
typedef struct WimaxT_CID_Range
	{
	int 		min;
	int			max; 
	} WimaxT_CID_Range; 

extern const char	*wimax_sched_type_name [WIMAXC_SCHED_TYPES_NUMBER];

/* Types of CDMA codes. */
typedef enum WimaxT_CDMA_Code_Type
	{
	WimaxC_CDMA_Initial_Ranging = 0, 
	WimaxC_CDMA_Periodic_Ranging, 
	WimaxC_CDMA_Bandwidth_Request, 
	WimaxC_CDMA_Handover_Ranging, 
	WimaxC_CDMA_Types_Number  /* leave last */
	} WimaxT_CDMA_Code_Type; 

/**************************************************/
/**** BS Parameters Published to Attached SSes ****/
/**************************************************/
/* This type is used to define a contigous range */
/* to be used for allocating CDMA codes. 		 */
typedef struct WimaxT_CDMA_Range
	{
	int 		min; 
	int			max;
	} WimaxT_CDMA_Range; 

/* This data structure is used to track the subframe */
/* utlization of data and mac in a burst and wastage */
/* utlization due to rectangulation in symbols.		 */
typedef struct WimaxT_Subframe_Utilization
	{
	int data_util_symbols;
	int mac_util_symbols;
	int total_util_symbols;
	int total_subframe_granted_symbols;
	} WimaxT_Subframe_Utilization;

typedef struct WimaxT_BS_Params
	{
	/* Use this data structure to group BS information items */
	/* that were previously maintained as separated State    */
	/* Variables in the MAC and control processes. This 	 */
	/* grouping together of BS-pertinent information eases   */
	/* on-the-fly substitution of the serving BS. 			 */
	Objid 				bs_mac_objid; 
	WimaxT_MAC_Address  bs_mac_address; 
	int					permbase;
	char				bs_name_str[512];

	/* The start/min range for ranging backoff window */
	int					rng_backoff_start; 
	/* The end/max range for ranging backoff window */
	int 				rng_backoff_end; 
	
	/* The start/min range for bw. req. backoff window */
	int 				bwr_backoff_start; 
	/* The end/max range for ranging backoff window.   */
	int					bwr_backoff_end; 
	
	/* The minimum and maximum tolerable power define 	*/
	/* interval of acceptable received power. Ranging   */
	/* issues corrections to the transmit power of the  */
	/* SS so that the received power at the BS falls    */
	/* within the tolerable interval. 					*/
	double			min_tolerable_power; 
	double 			max_tolerable_power; 
	
	/* Maximum number of SS nodes. This is used to upper */
	/* bound the range of CIDs. 						 */
	int				max_attached_ss; 
	
	/* The channel quality averaging parameter alpha_avg.*/
	double 			alpha; 
	
	/* Resource retain timer used for handover.			*/	
	double			resource_retain_timer_x_100ms;
	
	/* Capacity blocking per subframes */
	double							dl_subframe_block_fraction;
	double							ul_subframe_block_fraction;
	
	/* Number of MIMO transmitters. */
	int				number_of_transmitters; 
	
	/* The code sets for each type of CDMA codes are     */
	/* configured on the BS. Thus, the code sets belong  */
	/* to this structure (from where they can be disco-  */
	/* vered by the SS attaching to that BS).            */
	WimaxT_CDMA_Range			codeset [WimaxC_CDMA_Types_Number]; 

	/* Share the size of the BS identifier (8 or 48 bits*/
	/* for mobility (HO and scan) messages.				*/
	int				bs_id_size_bits;

	/* Used to identify the ASN-GW that serves this BS.	*/
	InetT_Address	asn_inet_address;

	/* Indicates if ASN is supported.					*/
	Boolean			asn_support_enabled;
	
	/* Used to pass HL packets that arrived via	*/
	/* ASN.										*/
	List* hl_pk_lptr;
	
	Sbhandle						ms_transfer_pk_buffer_sbhdl;
	Sbhandle						reassembly_buffer_sbhdl;
	
	Stathandle						dl_subrfame_data_util_stathdl;
	Stathandle						dl_subframe_mac_util_stathdl;
	Stathandle						dl_subframe_wastage_util_stathdl;

	Stathandle						ul_subrfame_data_util_stathdl;
	Stathandle						ul_subframe_mac_util_stathdl;
	Stathandle						ul_subframe_wastage_util_stathdl;
	
	Stathandle						dl_usable_frame_size_stathdl;
	Stathandle						ul_usable_frame_size_stathdl;
		
	WimaxT_MAC_Address				ms_txfer_mac;
	
	WimaxT_Subframe_Utilization		*dl_subframe_utlization_ptr;
	WimaxT_Subframe_Utilization		*ul_subframe_utlization_ptr;
	
	} WimaxT_BS_Params; 
	

/******* End BS Parameters to Attached SSes *******/
/**************************************************/

/**** Early ranging	decalrations				*****/
typedef struct WimaxT_Ranging_State
	{
	double 			t3; 
	Evhandle		t3_evhandle; 
	double			t4; 
	Evhandle		t4_evhandle; 
	int				current_backoff_slots; 
	int				current_window_slots;  
	int				min_window_slots; /* parsed from attribute */
	int				max_window_slots; /* parsed from attribute */

	/* The next 2 attributes are used to */
	/* provide end of retries condition. */
	int 			max_retries; /* parsed from attribute */
	int				num_retries;
	
	/* The power to start initial ranging. 	*/
	/* Every time initial ranging is done, 	*/
	/* the tx information is updated to    	*/
	/* these power settings. For now, the  	*/
	/* initial power settings are fixed 	*/
	/* for the entire simulation, based on  */
	/* the "Transmission Power" attribute. 	*/	
	double 			total_tx_power_watts; 
	double			subchnl_tx_pwr_watts; 

	} WimaxT_Ranging_State; 

/**** End of Ranging					*****/

/* Dim statistic array indexes.	*/
typedef enum WimaxT_UL_Service_Flow_Stat_Index
	{
	WimaxC_Queue_Size_Bytes,
	WimaxC_Queue_Size_Packets,
	WimaxC_Queuing_Delay_Sec,
	WimaxC_Load_Bits_Sec,
	WimaxC_Load_Packets_Sec,
	WimaxC_Traffic_Sent_Bits_Sec,
	WimaxC_Traffic_Sent_Packets_Sec,
	WimaxC_Traffic_Dropped_Bits_Sec,
	WimaxC_Traffic_Dropped_Packets_Sec,
	WimaxC_Information_Bits_Per_Symbol,
	WimaxC_Conn_Bw_Req_Size_Sent_Bytes,	
	WimaxC_Conn_Bw_Requirements_Bytes
	} WimaxT_UL_Service_Flow_Stat_Index;

/* Dim statistic array indexes.	*/
typedef enum WimaxT_DL_Service_Flow_Stat_Index
	{
	WimaxC_Received_Bits_Sec,
	WimaxC_Received_Packets_Sec,	
	WimaxC_Throughput_Bits_Sec,
	WimaxC_Throughput_Packets_Sec,	
	Wimax_Mac_Delay_Sec,
	WimaxC_Conn_Bw_Req_Size_Rcvd_Bytes,	
	WimaxC_Conn_Bw_Requirements_Rcvd_Bytes
	} WimaxT_DL_Service_Flow_Stat_Index;

/* Dim statistic array indexes for ARQ TX module.	*/
typedef enum WimaxT_Arq_Tx_Stat_Index
	{
	WimaxC_Arq_Sent_Pdu_Bsn,
	WimaxC_Arq_Retx_Pdu_Sent_Bits_Sec,	
	WimaxC_Arq_Retx_Pdu_Sent_Packets_Sec,
	WimaxC_Arq_Discard_Msg_Sent_Bits_Sec,		
	WimaxC_Arq_Discard_Msg_Sent_Packets_Sec,
	WimaxC_Arq_Discard_Msg_Sent_Bsn,	
	WimaxC_Arq_Sync_Loss_Timer_Expiration
	} WimaxT_Arq_Tx_Stat_Index;

/* Dim statistic array indexes for ARQ RX module.	*/
typedef enum WimaxT_Arq_Rx_Stat_Index
	{
	WimaxC_Arq_Received_Pdu_Bsn,
	WimaxC_Arq_Ack_Msg_Sent_Bits_Sec,		
	WimaxC_Arq_Ack_Msg_Sent_Packets_Sec,	
	WimaxC_Arq_Ack_Msg_Sent_Bsn,	
	WimaxC_Arq_Purge_Timer_Expiration
	} WimaxT_Arq_Rx_Stat_Index;

/* Duplexing technique */
/* Note: in Version1, we implement TDD only */
typedef enum WimaxT_Duplexing_Technique
	{
	WimaxC_TDD = 0, /* do not change */
	WimaxC_FDD
	} WimaxT_Duplexing_Technique; 


/* Purpose of a request element at */
/* the BS MAP generator. A request */
/* element refers in a general to  */
/* a demand for allocation on the  */
/* map that the MAP generator is   */
/* to fulfill. 					   */
typedef enum WimaxT_Request_Purpose
	{
	WimaxC_Harq_Retransmit_Data, /* retransmissions go on a separate burst */
	WimaxC_Harq_Data, /* HARQ is a separate burst, so must keep this purpose different.	*/
	WimaxC_Data,
	WimaxC_Poll, 
	WimaxC_Control, 
	WimaxC_Contention_Ini_HO_Rng,
	WimaxC_Contention_Per_Rng_Bwr,
	WimaxC_Fast_Feedback,
	WimaxC_CQICH,
	WimaxC_CQICH_Dealloc,
	WimaxC_CDMA_Alloc /* always keep last since it is assumed that */
	                  /* that all values after this value are used */
	                  /* for CDMA IEs. Not keeping this as the last*/
	                  /* would results in memory leaks and/or      */
	                  /* Program aborts                            */
	} WimaxT_Request_Purpose; 

/* Region on frame: UL, DL */
typedef enum WimaxT_Region
	{
	WimaxC_Region_UL, 
	WimaxC_Region_DL
	} WimaxT_Region;


typedef enum WimaxT_IE_Dim_Type
	{
	WimaxC_IE_Type1, 
	WimaxC_IE_Type2,
	WimaxC_IE_Type3, 
	WimaxC_IE_Type4,
	WimaxC_IE_Type_Invalid
	} WimaxT_IE_Dim_Type; 


/**********************************************/
/************ ARQ Data Structures *************/
/**********************************************/

/* ARQ_BSN_MODULUS.								*/
#define	ARQ_BSN_MODULUS							2048
#define	ARQ_BSN_MODULUS_HALF					1024
#define	WIMAXC_ARQ_BLOCK_RETRY_TIMER_EXPIRES	2000
#define	WIMAXC_ARQ_MAX_SDU_COUNT				65535

/* SDU sequence number counter.					*/
typedef struct WimaxT_Arq_Sdu_Number
	{
	int			range_count;
	int			count;
	} WimaxT_Arq_Sdu_Number;

/* Use carry any extra information needed in 	*/
/* a MAC SDU.									*/
typedef struct WimaxT_Mac_Header_Fields
	{
	int			header_type;
	int			cid; 
	int			type;
	
	/* ARQ Information.							*/
	/* ARQ information is stored/encoded into 	*/
	/* the MAC subheaders, since MAC subheaders	*/
	/* are not simulated explicitly (only their	*/
	/* overhead is taken into account), we store*/
	/* here the all ARQ values that are needed.	*/
	int			bsn_start;
	int			bsn_count;
	WimaxT_Arq_Sdu_Number sdu_start;	
	WimaxT_Arq_Sdu_Number sdu_end;		
	
	/* Grant Management Subheader Fiedls.		*/
	
	/* This is used for piggy back or extended 	*/
	/* piggy back BW requests.					*/
	int			piggy_back_bw_req;
	
	} WimaxT_Mac_Header_Fields;

/*Incomplete declarations			*/
typedef struct WimaxT_Service_Flow WimaxT_Service_Flow;
typedef struct WimaxT_Data_Plane_Config WimaxT_Data_Plane_Config;
typedef struct WimaxT_Shaper_Queue_Elem WimaxT_Shaper_Queue_Elem;
typedef struct WimaxT_Contention_Params WimaxT_Contention_Params; 

typedef enum WimaxT_Sdu_Position
	{
	WimaxT_Sdu_Pos_Invalid    = -2,
	WimaxT_Sdu_Pos_Seg_Buffer = -1
	} WimaxT_Sdu_Position;
	
/* ARQ Block states.							*/
typedef enum WimaxT_Block_State
	{
	WimaXT_Block_State_Non_Sent,
	WimaxT_Block_State_Oustanding,
	WimaxT_Block_State_Wait_For_Retx,
	WimaxT_Block_State_Discarded
	} WimaxT_Block_State;

/* ARQ information within the SDU level.		*/
typedef struct WimaxT_Arq_Next_Sdu_Info
	{
	int							total_blocks;
	int							rem_blocks;
	double						rem_size;
	double						total_size;
	int							q_position;
	Packet*						sdu_pkptr;
	} WimaxT_Arq_Next_Sdu_Info;

/* Data structure for the ACK Type (for selective ack support)	*/
typedef enum WimaxT_ARQ_ACK_Type
	{
	selective_ack_only, /* Not supported in WiMAX standard any longer.		*/
	cumulative_ack_only, /* supported in OPNET								*/
	cumulative_and_selective_bitmap_ack, /* Supported in OPNET				*/
	cumulative_and_selective_block_seq_ack /* Supported in OPNET			*/
	} WimaxT_ARQ_ACK_Type;

/* ARQ parameters stored on per connection 		*/
/* basis. This values are populated with the 	*/
/* ARQ attributes under the configuration of 	*/
/* each flow.									*/
typedef struct WimaxT_Arq_Conn_Parameters
	{
	int							wnd_size;					
	int							block_size;
	double						retry_time_interval_sec;
	double						block_lifetime_interval_sec;
	double						arq_feedback_time_sec;	
	double						purge_interval_sec;
	double						sync_loss_interval_sec;
	Boolean						in_sequence_delivery_enabled;
	WimaxT_ARQ_ACK_Type			ack_type;
	} WimaxT_Arq_Conn_Parameters;

typedef List	WimaxT_Arq_Rx_Buffer;

typedef struct WimaxT_Arq_In_Sequence_Sdu_Element
	{
	WimaxT_Arq_Sdu_Number*	sdu_seq_info_ptr;
	Packet*					sdu_pkptr;
	} WimaxT_Arq_In_Sequence_Sdu_Element;

/* Representation of the ARQ TX module.			*/
typedef struct WimaxT_Arq_Tx_Module_Data
	{
	List*						retx_buffer_lptr;
	int							wnd_start;
	int							next_bsn_bwr;
	WimaxT_Arq_Next_Sdu_Info	next_sdu_bwr_info;
	int							next_bsn_bwg;
	WimaxT_Arq_Next_Sdu_Info	next_sdu_bwg_info;
	Evhandle					sync_loss_evhdl;
	Evhandle					discard_evhdl;
	int							bsn_to_discard;
	WimaxT_Arq_Conn_Parameters*	arq_params_ptr;
	WimaxT_Service_Flow*		service_flow_ptr;	
	double						last_wnd_update_time;
	double						last_rcvd_sdu_time;
	double						sync_loss_lock_enabled;	
	WimaxT_Shaper_Queue_Elem*	tx_module_ptr;	
	WimaxT_Arq_Sdu_Number		next_sdu;
	WimaxT_Arq_Sdu_Number		sdu_to_discard;	
	int							burst_padding_overhead_bytes;
	} WimaxT_Arq_Tx_Module_Data;

/* Representation of PDUs (set of blocks) stored	*/
/* for retransmission.								*/
typedef struct WimaxT_Arq_Retx_Pdu
	{
	Packet*						pdu_pkptr;
	Evhandle					retry_lifetime_evhdl;
	double						target_block_lifetime_end;
	int							retry_count;
	double						pdu_size_bits;
	int							pdu_size_blocks;
	WimaxT_Block_State			state;
	int							intital_bsn;
	int							bsn_count;
	WimaxT_Arq_Tx_Module_Data*	arq_tx_ptr;	
	} WimaxT_Arq_Retx_Pdu;

/* Representation of the ARQ TX module.			*/
typedef struct WimaxT_Arq_Rx_Module_Data
	{
	int							highest_bsn;
	int							wnd_start;
	Evhandle					arq_feedback_timer_evhdl;
	WimaxT_Arq_Conn_Parameters*	arq_params_ptr;
	List*						rx_bsn_lptr;
	WimaxT_Service_Flow*		service_flow_ptr;		
	WimaxT_Arq_Rx_Buffer*		rx_buffer_ptr;
	WimaxT_Arq_Sdu_Number		next_sdu;
	} WimaxT_Arq_Rx_Module_Data;

typedef struct WimaxT_Arq_Bsn_List_Element
	{
	int							start;
	int 						count;
	Evhandle					purge_evhdl;
	WimaxT_Arq_Rx_Module_Data* 	arq_rx_module_data_ptr;	
	WimaxT_Arq_Sdu_Number 		sdu_start;	
	WimaxT_Arq_Sdu_Number 		sdu_end;		
	} WimaxT_Arq_Bsn_List_Element;

/**********************************************/
/************ HO Data Structures *************/
/**********************************************/
#define WIMAXC_MOB_NBR_ADV_DCD_SETTINGS_SIZE_BITS	56	
#define WIMAXC_MOB_NBR_ADV_UCD_SETTINGS_SIZE_BITS	96
#define WIMAXC_MOB_NBR_ADV_NBR_INFORMATION_SIZE_BITS	120 + WIMAXC_MOB_NBR_ADV_DCD_SETTINGS_SIZE_BITS + WIMAXC_MOB_NBR_ADV_UCD_SETTINGS_SIZE_BITS


#define WIMAXC_MOB_SCN_START_CODE					5000
#define WIMAXC_MOB_SCN_START_N_INTERVAL_CODE		5001
#define WIMAXC_MOB_SCN_MODE_CODE					5002
#define WIMAXC_MOB_SCN_START_P_INTERVAL_CODE		5003

#define WIMAXC_HO_RETRY_EXPIRY_CODE					5010

#define WIMAXC_MOB_SCN_END_P_INTERVAL_CODE			333

#define TARGET_BS_MEASURE_FAILED					5100

#define WIMAXC_MEASUREMENT_NOTIFICATION_CODE		6000


#define wimax_bs_mobility_config_get(_data_plane_config_ptr)	(_data_plane_config_ptr->bs_mobility_config_ptr)
#define wimax_ms_mobility_config_get(_data_plane_config_ptr)	(_data_plane_config_ptr->ms_mobility_config_ptr)	
#define wimax_nbr_adv_module_get(_bs_mobility_config_ptr)	(_bs_mobility_config_ptr->nbr_adv_module_ptr)
#define wimax_nbr_adv_config_get(_bs_mobility_config_ptr)	(_bs_mobility_config_ptr->nbr_adv_module_ptr->nbr_adv_config_ptr)
#define wimax_nbr_adv_bs_shared_info_get(_bs_mobility_config_ptr)	(_bs_mobility_config_ptr->nbr_adv_module_ptr->advertised_bs_info_ptr)

#define wimax_bs_scan_module_get(_mobility_config_ptr)	(_mobility_config_ptr->scan_module_ptr)
#define wimax_bs_ho_module_get(_mobility_config_ptr)	(_mobility_config_ptr->ho_module_ptr)
#define wimax_ms_scan_nbr_adv_list_empty(_ms_scan_module_ptr) ((_ms_scan_module_ptr->nbr_list_lptr == OPC_NIL)||(op_prg_list_size(_ms_scan_module_ptr->nbr_list_lptr) == 0))

#define wimax_ms_scan_module_get(_mobility_config_ptr)	(_mobility_config_ptr->scan_module_ptr)
#define wimax_ms_scan_state_get(_mobility_config_ptr)	&(_mobility_config_ptr->scan_module_ptr->scan_mode_state)
#define wimax_ms_scan_module_M_get(_ms_scan_module_ptr) (_ms_scan_module_ptr->scan_mode_state.scan_start_offset_M)
#define wimax_ms_scan_module_N_get(_ms_scan_module_ptr) (_ms_scan_module_ptr->scan_mode_state.scan_interval_values.scan_interval_duration_N)
#define wimax_ms_scan_module_P_get(_ms_scan_module_ptr) (_ms_scan_module_ptr->scan_mode_state.scan_interval_values.scan_interleaving_duration_P)
#define wimax_ms_scan_module_T_get(_ms_scan_module_ptr) (_ms_scan_module_ptr->scan_mode_state.scan_interval_values.scan_iterations_count_T)	

#define wimax_bs_scan_module_M_get(_bs_scan_module_ptr) (_bs_scan_module_ptr->scan_start_offset_M)

#define wimax_scan_current_interval_type_get(_scan_mode_state_ptr) (_scan_mode_state_ptr->scan_mode_state.current_scan_interval)

#define wimax_scan_ms_scan_interval_is_N(_scan_mode_state_ptr)  (_scan_mode_state_ptr != OPC_NIL && _scan_mode_state_ptr->scan_mode_state.current_scan_interval == wimaxc_scan_interval_N)
#define wimax_scan_ms_scan_interval_is_P(_scan_mode_state_ptr)	(_scan_mode_state_ptr != OPC_NIL && _scan_mode_state_ptr->scan_mode_state.current_scan_interval == wimaxc_scan_interleaving_P)
#define wimax_scan_ms_scan_interval_is_M(_scan_mode_state_ptr)  (_scan_mode_state_ptr != OPC_NIL && _scan_mode_state_ptr->scan_mode_state.current_scan_interval == wimaxc_scan_start_offset_M)
#define wimax_scan_ms_scan_interval_is_off(_scan_mode_state_ptr)  (_scan_mode_state_ptr == OPC_NIL || _scan_mode_state_ptr->scan_mode_state.current_scan_interval == wimaxc_scan_off)

#define wimax_scan_ms_scan_mode_active(_scan_mode_state_ptr)	(wimax_scan_ms_scan_interval_is_N(_scan_mode_state_ptr) || wimax_scan_ms_scan_interval_is_P(_scan_mode_state_ptr))
#define wimax_scan_ms_req_msg_sent(_scan_module_ptr) 			(_scan_module_ptr->mob_scn_req_pkptr != OPC_NIL)
#define wimax_ho_ms_req_msg_sent(_ho_module_ptr) 			(_ho_module_ptr->mob_msho_req_pkptr != OPC_NIL)
#define wimax_scan_N_intervals_left_get(_scan_mode_state_ptr) (_scan_mode_state_ptr->scan_mode_state.interval_couter_N)
#define wimax_scan_P_intervals_left_get(_scan_mode_state_ptr) (_scan_mode_state_ptr->scan_mode_state.interval_couter_P)	
#define wimax_scan_T_iterations_left_get(_scan_mode_state_ptr) (_scan_mode_state_ptr->scan_mode_state.interval_couter_N.iterations_counter_T)

/* The threshold value that is used to start scanning mode is the first threshold in the table.			*/
#define wimax_scan_mode_start_threshold_value(_scan_module_ptr)	(_scan_module_ptr->scan_config_params.scan_interval_values_array[0].scan_threshold)

#define wimax_nbr_adv_enabled(_data_plane_config_ptr)	((_data_plane_config_ptr->bs_mobility_config_ptr->nbr_adv_module_ptr != OPC_NIL) && (_data_plane_config_ptr->bs_mobility_config_ptr->nbr_adv_module_ptr->nbr_adv_config_ptr->nbr_bs_lptr != OPC_NIL))
#define wimax_nbr_adv_nbr_list_size_get(_nbr_list_lptr)		(_nbr_list_lptr == OPC_NIL ? 0 : op_prg_list_size (_nbr_list_lptr))

#define wimax_is_scan_mode_event(_intrpt_code,_intrpt_type)	(_intrpt_type == OPC_INTRPT_SELF && _intrpt_code >= WIMAXC_MOB_SCN_START_CODE && _intrpt_code <= WIMAXC_MOB_SCN_START_P_INTERVAL_CODE)	

#define wimax_scan_mode_svc_flow_is_blocked(_srv_flow_ptr)	(_srv_flow_ptr->ss_info_ptr->ms_scan_state_ptr != OPC_NIL && wimax_scan_ms_scan_interval_is_N(_srv_flow_ptr->ss_info_ptr->ms_scan_state_ptr))

#define wimax_phy_tx_info_get(_data_plane_ptr)		(WrlsT_Transmitter_Info*) (_data_plane_ptr)->txm_phy_info_ptr

#define wimax_ms_ho_module_get(_mobility_config_ptr)	(_mobility_config_ptr->ho_module_ptr)

#define wimax_scan_svc_flow_is_blocked(_service_flow_ptr) ((_service_flow_ptr->sfid!=WIMAX_SFID_CDMA_BWR)&&(_service_flow_ptr->sfid!=WIMAX_SFID_INITIAL_RNG)&&(_service_flow_ptr->dest_mac_addr!=MAC_BROADCAST_ADDR)&&(wimax_scan_ms_scan_interval_is_N(_service_flow_ptr->ss_info_ptr->ms_scan_state_ptr)))

#define wimax_ho_resource_retain_timer_active(_data_plane_ptr) (_data_plane_ptr->ms_mobility_config_ptr->ho_module_ptr->resource_retain_timer_active)
#define wimax_bs_ho_ms_resource_retain_timer_active(_ms_info_ptr) ((_ms_info_ptr!=OPC_NIL)&&(_ms_info_ptr->ms_ho_state_ptr!=OPC_NIL)&&(_ms_info_ptr->ms_ho_state_ptr->resource_retain_timer_active))

#define wimax_ho_candidate_refresh_info_get(_data_plane_ptr) (_data_plane_ptr->ms_mobility_config_ptr->scan_module_ptr->nbr_candidate_refresh)

#define wimax_ss_mobility_enabled(_data_plane_ptr) (_data_plane_ptr->ms_mobility_config_ptr!=OPC_NIL)

#define WIMAXC_CONSECUTIVE_SCAN_FRAMES_PER_NBR_BS			1

/* Dim statistic array indexes for ARQ RX module.	*/
typedef enum WimaxT_Mob_Nbr_Adv_Ms_Stat_Index
	{
	WimaxC_Mob_Nbr_Adv_Msg_Received_Bits_Sec,
	WimaxC_Mob_Nbr_Adv_Msg_Received_Packets_Sec
	} WimaxT_Mob_Ms_Stat_Index;
	
typedef struct 
	{
	WimaxT_BS_ID*				bs_id_ptr; 	/* BS ID is used as the PN code for each BS.	*/
	const char* 		name_str;
	WimaxT_BS_Params*	bs_params_ptr;
	} WimaxT_Bs_Nbr_Adv_Info;

typedef struct
	{
	WimaxT_Bs_Nbr_Adv_Info* nbr_info_ptr;
	double 					distance;
	int						nbr_info_size_bits;
	} WimaxT_Bs_Nbr_List_Element;

typedef struct
	{
	int			nbr_adv_interval_frames;
	int*		neighborhoods_id_array;
	int			neighborhoods_count;
	int			neighbors_max_count;
	List*		nbr_bs_lptr;   /* Stores WimaxT_Bs_Nbr_Element	*/
	int			nbr_total_info_size_bits;
	} WimaxT_Bs_Nbr_Adv_Config;

typedef struct 
	{
	WimaxT_Bs_Nbr_Adv_Config* 	nbr_adv_config_ptr;		/* NBR ADV settings.	*/				
	int							nbr_adv_counter;		/* Used to find the frame to send MOB_NBR-ADV.	*/
	WimaxT_Bs_Nbr_Adv_Info* 	advertised_bs_info_ptr;	/* Informatiod shared with other BS nodes.	*/
	
	Stathandle	nbr_adv_msg_sent_bits_sec_stathdl;
	Stathandle	nbr_adv_msg_sent_packets_sec_stathdl;
	} WimaxT_Nbr_Adv_Module_Info;


/******* SCAN ***********/
typedef enum WimaxT_Scan_Interval_Type
	{
	wimaxc_scan_off 			= -1,
	wimaxc_scan_interleaving_P	= 0,
	wimaxc_scan_interval_N,	
	wimaxc_scan_start_offset_M	
	} WimaxT_Scan_Interval_Type;

typedef struct
	{
	double		scan_threshold;
	int			scan_interval_duration_N;
	int			scan_interleaving_duration_P;
	int			scan_iterations_count_T;
	} WimaxT_Scan_Interval_Values;

typedef struct
	{
	int								scan_threshold_count;
	WimaxT_Scan_Interval_Values*	scan_interval_values_array;
	} WimaxT_Configured_Scan_Interval_Parameters;

typedef struct
	{
	int counter;
	int iterations_counter_T;
	int	init_value;
	} WimaxT_Scan_Interval_Counter;

typedef struct
	{
	WimaxT_Scan_Interval_Type		current_scan_interval;
	WimaxT_Scan_Interval_Counter	interval_couter_N;
	WimaxT_Scan_Interval_Counter	interval_couter_P;
	} WimaxT_Scan_State;

typedef struct
	{
	WimaxT_Scan_Interval_Values		scan_interval_values;
	WimaxT_Scan_State				scan_mode_state;
	double							frame_duration;
	int								scan_start_offset_M;
	Evhandle						scan_start_evhdl;
	int								basic_cid;
	double							last_mob_scn_req_time;
	} WimaxT_Ms_Scan_Mode_State;

typedef struct
	{
	int 	retx_counter;
	double 	retx_wait_time_msec_T44;
	int 	max_retries;
	} WimaxT_Scan_Request_Parameters;

/* SS Scanning Module.							*/
typedef struct
	{
	WimaxT_Configured_Scan_Interval_Parameters	scan_config_params;
	WimaxT_Scan_Request_Parameters				scan_req_params;
	WimaxT_Ms_Scan_Mode_State					scan_mode_state;
	int											nbr_currently_scanned_index;
	int											nbr_count;
	int											nbr_candidate_list_index;
	double										nbr_candidate_measurement;
	List*										nbr_list_lptr;
	PrgT_Bin_Hash_Table*						nbr_hash_tbl;
	WimaxT_BS_ID								nbr_candidate_id;
	WimaxT_BS_ID								serving_bs_id;
	WimaxT_BS_ID								old_serving_bs_id;
	Packet*										mob_scn_req_pkptr;
	Stathandle									interval_type_stathdl;	
	Boolean										start_handover;
	Boolean										nbr_candidate_refresh;  
	Boolean										nbr_list_updated;
	Evhandle									scan_target_bs_evhdl;
	Evhandle									scan_msg_retx_evhdl;
	Evhandle 									next_frame_time_evhdl;
	}WimaxT_Ms_Scan_Module_Info;

/* BS Scanning Module.							*/
typedef struct
	{
	WimaxT_Configured_Scan_Interval_Parameters	scan_config_params;
	int											bs_id_size_bits;
	int											scan_start_offset_M;
	WimaxT_Ms_Scan_Mode_State*					scan_mode_state_array;
	List*										scan_mode_state_lptr;	
	PrgT_Bin_Hash_Table*						scan_mode_state_htbl_ptr;
	Boolean										scan_activity_detected;
	}WimaxT_Bs_Scan_Module_Info;


typedef struct
	{
	double 	time_average_value;
	double	time_of_collection;
	} WimaxT_Measurement_Record;
	
typedef struct
	{
	WimaxT_Bs_Nbr_List_Element* 	nbr_bs_info_ptr;
	WimaxT_Measurement_Record		measurement;
	int								ho_req_attempts;
	} WimaxT_Nbr_Bs_Scan_List_Element;


/****** Handover Modules**********/

/* Individual HO state for each MS in a given serving	*/
/* BS node. States are stored at:						*/
/* WimaxT_Bs_Ho_Global_State-ms_ho_state_lptr for 		*/
/*    sequential access.								*/	
/* WimaxT_Associated_SS_Info-mobility module (for		*/
/*    random access.									*/

typedef enum WimaxT_Mob_Status
	{
	wimaxc_mob_disabled = 0,
	wimaxc_mob_enabled		
	} WimaxT_Mob_Status;

typedef enum WimaxT_Mob_Ho_Ind_Type
	{
	wimaxc_ho_ind_type_serv_bs_release = 0,
	wimaxc_ho_ind_type_ho_cancel,
	wimaxc_ho_ind_type_ho_reject,	
	wimaxc_ho_ind_type_reserved	
	}WimaxT_Mob_Ho_Ind_Type;

typedef struct
	{
	int					last_mob_ho_msg_received;
	
	/* Count of number of target base stations		*/
	int 				target_bs_list_count;			
	
	/* Count the number of responses recieved  if	*/
	/* asn is enabled.								*/
	int					rsp_count;
	
	/* Count the number of negative responses 		*/ 
	/* recieved  if asn is enabled.					*/
	int					neg_rsp_count;
	Evhandle			resource_retain_timer_evhdl;
	Boolean				resource_retain_timer_active;
	Boolean				HO_started;
	
	Boolean				is_bsho_response_sent;
	
	/*List of Target Candidates 					*/
	List*				target_bs_list_lptr;			
	
	WimaxT_BS_ID		target_BS;
	} WimaxT_Bs_Ms_Ho_State;

typedef struct
	{
	List*					ms_ho_state_lptr; /* Stores	WimaxT_Bs_Ms_Ho_State */
	int						resource_retain_timer_x_100ms;
	Boolean					global_resource_retain_timer_expired;
	PrgT_Bin_Hash_Table* 	ms_shared_context_htbl_ptr; /* Stores any MS context (e.g. flows) that have been transfered via the ASN network. */
	} WimaxT_Bs_Ho_Global_State;


/* A data structure that is used to represent */
/* a target BS. This is added to a list when  */
/* sending a list of target BS to the serving */
/* BS										  */
typedef struct
	{
	WimaxT_BS_ID	target_id;
	int 			target_list_index;
	Boolean			target_response;
	} WimaxT_Ho_Target_List_Element;

typedef struct
	{
	List *target_bs_list_lptr;
	int	  counter;
	}  WimaxT_Ho_Target_Info;
	
typedef struct 
	{
	int							retx_wait_time_frames;
	int							old_sbs_bsid;
	int 						max_retries;	
	int 						retx_counter;
	int							max_ho_attempts_per_bs;
	double						ho_hysterisis;
	double						ho_multitarget_hysteresis;	/* Multitarget hysteresis for HO		*/
	double						retx_wait_time_sec;
	double						old_tx_pwr_total_watts;
	double						old_tx_pwr_subchnl_watts;
	double						msho_req_send_time;
	Packet*						mob_msho_req_pkptr;
	Evhandle					ho_msg_retx_evhdl;
	Evhandle					resource_retain_timer_evhdl;
	Boolean						resource_retain_timer_active;
	WimaxT_Ranging_State		old_sbs_ranging_state;
	WimaxT_BS_Params*			old_sbs_bs_params_ptr;
	WimaxT_CID					old_basic_cid;
	Stathandle					ho_delay_sec_stathdl;
	} WimaxT_Ms_Ho_Parameters;

/****** Mobility Modules.	******/

/* BS Mobility Module.							*/
typedef struct 
	{
	WimaxT_Nbr_Adv_Module_Info* 	nbr_adv_module_ptr;
	WimaxT_Bs_Scan_Module_Info*		scan_module_ptr;
	WimaxT_Bs_Ho_Global_State*		ho_module_ptr;
	} WimaxT_Bs_Mobility_Config;

/* MS Mobility Module.							*/
typedef struct 
	{
	WimaxT_Ms_Scan_Module_Info* 	scan_module_ptr;
	WimaxT_Ms_Ho_Parameters*		ho_module_ptr;
		
	/* The MS does not require a NBR ADV module just add the NBR ADV	*/
	/* statistics directly into the mobility module.					*/
	Stathandle	nbr_adv_msg_received_bits_sec_stathdl;
	Stathandle	nbr_adv_msg_received_packets_sec_stathdl;
	} WimaxT_Ms_Mobility_Config;

/**********************************************/
/******* Service Flows Data Structures ********/
/**********************************************/
typedef enum 
	{ 
	WimaxC_Direction_DL,
	WimaxC_Direction_UL, 
	WimaxC_Direction_Both  /* control connections are bi-directional */
	} WimaxT_Service_Flow_Direction;

/* A service flow can have one of four   */
/* possible scheduling types: UGS, rtPS, */
/* nrtPS, Best Effort, ertPS.			 */
typedef enum WimaxT_Scheduling_Type
	{
	WimaxC_UGS, 
	WimaxC_rtPS,
	WimaxC_nrtPS,
	WimaxC_Best_Effort,
	WimaxC_ertPS
	} WimaxT_Scheduling_Type;

/* Parameter set of a service flow - Global to the network */
typedef struct WimaxT_SF_Params
	{
	/* Scheduling Type */
	WimaxT_Scheduling_Type	scheduling_type; 

	/* Traffic priority is a tie-breaker, */
	/* if everything else is equal.	      */ 
	int					traffic_priority; 

    /* Maximum Sustained Traffic Rate (bps) */
	int					max_sustained_traffic_rate; 
	/* Minimum Reserved Traffic Rate (bps)  */
	int					min_reserved_traffic_rate; 
	/* Maximum Traffic Burst (bytes) 	*/
	unsigned int		max_traffic_burst; 
	
	/* Admitted/rejected capacity in symbols per frame.*/
	int					admitted_bw_spf;	
	
	/* UGS only: time between two consecutive grants */
	double				max_latency; 
	
	/* rtPS, nrtPS: time between consecutive  */
	/* unsolicited polls. 					  */
	double 				inter_poll_time; 
	
	/* Admitted/rejected polling overhead in bps.	*/
	double				polling_overhead_bps;
	} WimaxT_SF_Params; 


/* Allocation state for an ertPS service flow.	*/
typedef struct WimaxT_Ertps_State
	{
	double		current_allocation_symbols;
	double		max_allocation_symbols;	
	double		last_evaluation_time;
	} WimaxT_Ertps_State;

/* definition of modulation and coding structures */
typedef struct WimaxT_Modulation_Info
	{
	int bits_per_symbol;
	int modulation_index;
	} WimaxT_Modulation_Info;

/* The coding structure includes a field to store the coding rate,    */
/* a field to store the coding index, which is used for indexing the  */
/* modulation table, and a repetition factor to account for the       */
/* number of times a PHY layer fec block is repeated for repetition   */
/* coding.                                                            */
typedef struct WimaxT_Coding_Info
	{
	double	coding_rate;
	int 	coding_index;
	int 	repetition_factor;
	} WimaxT_Coding_Info;

/* CQICH Structure for CQI Feedback                */
typedef struct WimaxT_Associated_SS_CQI_Info 
	{
	int cqich_period;
	List * ss_info_lptr; /* List of WimaxT_Associated_SS_Info */
	} WimaxT_Associated_SS_CQI_Info;

/* Define the structure that will hold information */
/* about the burst profiles                        */
typedef struct WimaxT_Burst_Profile_Info
	{
	double min_entry_threshold;
	double man_exit_threshold;
	WimaxT_Modulation_Info * mod_info_ptr;
	WimaxT_Coding_Info * coding_info_ptr;
	} WimaxT_Burst_Profile_Info;

typedef struct WimaxT_Burst_Profile_Set 
	{
	char * profile_set_name;
	List * burst_profile_info_lptr; 
    /* List of WimaxT_Burst_Profile_Info */
	} WimaxT_Burst_Profile_Set;

/* Forward definintion.							*/
typedef struct WimaxT_Associated_SS_Info	WimaxT_Associated_SS_Info;

/**********************HARQ Parameters**************************************/
/* This data structure stores the modulation and coding information 	*/
/* which will be used by a retransmitted HARQ packet. This data 		*/
/* structure is a WiMAX specific data structure and will be passed 		*/
/* to the HARQ package to be updated in the  HarqT_Transmission_State  	*/
/* which has a field harq_tx_state_info_ptr for storing generic pointer */
/* for client specific data structures. 								*/
typedef struct WimaxT_Harq_Retransmit_Phy_Info
	{
	WimaxT_Modulation_Info	 *mod_info_ptr;
	WimaxT_Coding_Info		 *coding_info_ptr;
	} WimaxT_Harq_Retransmit_Phy_Info;

/* HARQ specific information in the WimaxT_IE				*/
typedef struct WimaxT_Harq_IE_Info
	{
	int									mode; /* This field is not currently used. It is a placeholder for future enhancement beyong "Chase Combining"	*/
	int									RCID_Type; /* If this field is set to anything other than normal RCID, appropriate number of bits are subtracted from the size_bits of IE	*/
	int									acid; /* HARQ channel that is carrying this burst	*/
	int									AI_SN;	/* Whether this burst represents a new transmission or a retransmission. Also used for "implicit ACK" for UL flows.	*/
	Boolean								is_harq_buffer_full; /* Whether this HARQ buffer has filled up to its capacity.												*/
	Boolean								is_implicit_ack; /* This is useful only for the UL and indicates if the IE represents an implicit acknowledgement.			*/
	WimaxT_Harq_Retransmit_Phy_Info*	harq_rtx_info_ptr; /* Information for HARQ retransmission - at a minimum, MCS of original transmission */
	} WimaxT_Harq_IE_Info;

/* Indicator of whether HARQ sub-burst was created fully/partially or not at all in response to incoming request element.	*/
typedef enum WimaxT_Harq_IE_Creation_Indicator
	{
	Request_Fully_Absorbed,  			/* The HARQ channel absorbed the whole request element.				*/
	Request_Partially_Absorbed, 		/* The HARQ channel absorbed request element partially.				*/
	Request_Not_Absorbed 				/* There is no HARQ channel available to absorb the request element.*/
	} WimaxT_Harq_IE_Creation_Indicator;

/* This is a macro to return harq handle for the given service flow ptr */
/* based on the direction. This is used especially for processing 		*/
/* harq retransmission bandwidth requests.								*/
#define wimax_harq_conn_handle_get(svc_flow_ptr) ((svc_flow_ptr->direction == WimaxC_Direction_DL)? (svc_flow_ptr->ss_info_ptr->harq_transmission_handle) :(svc_flow_ptr->ss_info_ptr->harq_reception_handle))

/**************************************************************************/

/* WimaxT_Service_Flow: representation of a service flow */
/* This is the structure used to contain the parameters  */
/* of the service flow read in the attribute parsing stage */

/* For overall memory efficiency of the Wimax model, we  */
/* envisage keeping this structure allocated only once   */
/* in memory for each service flow. Thus, to prevent     */
/* any problems arising from different context pointing  */
/* to the same memory area, we only allow writing to     */
/* structure in the initial parsing stage, after which   */
/* the contents should be read-only. 					 */
struct WimaxT_Service_Flow
	{
	/* Service Flow ID */
	WimaxT_SFID		   sfid; /* Initialized in parsing stage. */
							 /* SFID should be unique per SS. */
							 /* It is used as an identifier   */
							 /* to differentiate between the  */
							 /* DSA transactions going on b/w */
							 /* the SS and the BS. There will */
							 /* be one DSA transaction per    */
							 /* per service flow (UL or DL)   */
							 /* defined between SS and BS.    */

	/* Connection ID */
	WimaxT_CID			cid; /* Initialized to WimaxC_Undefined.  */
							 /* Later, after DSA exchanges, the   */
							 /* cid should be set to a valid CID. */
							 /* Checking CID tells if DSA stage   */
							 /* completed successfully for this   */
							 /* connection.						  */

	/* Stores the previous CID assigned to this flow.	*/
	WimaxT_CID			old_cid;	

	/* Basic CID, same for all service   */
	/* flows between the same SS-BS pair */
	WimaxT_CID		basic_cid; /* The basic CID is needed in decoding */
							   /* the UL-MAP in the SS. 			  */ 
	
	WimaxT_MAC_Address	dest_mac_addr; /* used to build mac and classifiers */
									   /* The destination MAC address can   */
									   /* change for mobile nodes. 		    */

	/* Access to the data plain that owns the	*/
	/* current service flow.					*/
	WimaxT_Data_Plane_Config*	data_plane_info_ptr;

	int					dest_instrm_index; /* Need to know the index of the */
										   /* destination mac's lower layer */
										   /* instream for direct delivery. */
	
	Objid				dest_mac_objid; /* used for direct delivery of  */
										/* packets related to this flow	*/
	
	Objid				src_mac_objid;  /* when carrying the service flow  */
										/* in the DS-REQ, used to advertise*/
										/* the SS mac objid for UL flows,  */
										/* so that the grant mechanism at  */
										/* BS learns it. 				   */
	
	
	Objid			   src_rx_objid; /* when carrying the service flow in  */
									 /* the DSA-REQ, used to advertise the */
									 /* the SS rx objid, so that the latter*/
									 /* can be used as a key to retrieve   */
									 /* the appropriate channel instance   */
									 /* when a packet broadcast from the BS*/
									 /* reaches the SS of rx objid. 	   */
	
	int					src_instrm_index; /* used only in UL flows, so the */
										/* DSA-RSP message can be delivered*/
										/* from the BS. 				   */
										
	
	char*				service_class_name;
	
	int					class_id;	/* Class id is one-to-one with the service_class_name. 	   */
									/* It introduced to facilitate more efficient hash keying. */
	
	/* Flow Parameters */
	WimaxT_SF_Params*	params_ptr; 

	/* We keep an idle timer, to be able to reuse space    */
	/* in admission control, from connection that reserved */
	/* it but have not been using it for a while. 		   */
	/* The idle time feature is not in the Standard, but   */
	/* we introduce it as a possible efficiency mechanism. */
	/* An event handler is associated with this idle timer,*/
	/* and is found in the data plane. We have not placed  */
	/* the event handler in this structure, because the    */
	/* event handler can change values many times, while   */
	/* this structure should only contain read-only members*/
	double				idle_time; 

	int					avg_sdu_size; /* in bits */
	
	/* Reference to the Burst Profile (kept constant) */
	
	WimaxT_Service_Flow_Direction direction; /* direction can be UL or DL*/

	/* Indicates if the modulation and coding are adaptive */
	/* for this particular service flow                    */
	Boolean             is_amc_enabled;
	
	/* The Modulation and Coding settings */
	/* on a service flow are parsed once  */
	/* in the SS and can be overwritten   */
	/* by the BS only. These are the only */
	/* writeable members of the Service   */
	/* Flow type. All else are read-only. */
	/* READ/WRITE members begin here: 	  */
	WimaxT_Modulation_Info ** mod_info_pptr;
	WimaxT_Coding_Info ** coding_info_pptr;
	
	int			max_data_buffer_size_bytes;
	
	char 		*src_node_name_ptr;
	char 		*dest_node_name_ptr;	

	/* ARQ parameters for this service flow.	*/
	WimaxT_Arq_Conn_Parameters*		arq_params_ptr;
	
	/* HARQ Parameters for this service flow.	*/
	HarqT_Conn_Parameters*			harq_conn_params_ptr;
	
	/* HARQ flag: A flag that indicates if this service flow is currently blocked.		*/
	/* This happens when the frame has enough space to put data, but underlying HARQ is all blocked up due to unavailability of acids.	*/
	Boolean							harq_blocked;
	
	/* Fragmentation/packing enabled/disabled.	*/
	Boolean		frag_pack_enabled;
	
	/* PDU dropping probability for 			*/
	/* non-efficiency mode.						*/
	double		pdu_drop_probability;		
	
	/* ertPS resource allocation state.			*/
	WimaxT_Ertps_State	*ertps_state_ptr;

	WimaxT_Associated_SS_Info*	ss_info_ptr;	
		
	/* IS CRC Overhead enabled for this service */
	/* flow?                                    */
	Boolean      crc_overhead_enabled;

	/* Dimensioned statistics about connection */
	/* behavior are kept on the service flow   */
	/* underlying the connection. 			   */
	OmsT_Dim_Stat_Handle   tx_stat_handle_array [12];
	OmsT_Dim_Stat_Handle   rx_stat_handle_array [7]; 
	OmsT_Dim_Stat_Handle   arq_tx_stat_handle_array [9]; 
	OmsT_Dim_Stat_Handle   arq_rx_stat_handle_array [6]; 

 	/* READ/WRITE members end here.       */
	};

/******* End Service Flows Data Structures ********/
/**************************************************/

/**********************************************/
/**** Admission Control Data Structures *******/
/**********************************************/

/* Forward definitions */
typedef struct WimaxT_Ps_Poll_Injector		WimaxT_Ps_Poll_Injector; 
typedef struct WimaxT_UGS_Request_Injector 	WimaxT_UGS_Request_Injector; 

/* This is the type of the element inserted in the   */
/* admission control hash. It contains a pointer to  */
/* the service flow, as well as the outcome of the   */
/* admission control decision. This way, when a DSA  */
/* arrives we can check if the corresponding flow    */
/* has already been admitted or not. 				 */
/* The memory for this elements is allocated on      */
/* insertion - it is released on connection release. */
typedef struct WimaxT_Admission_Element
	{
	WimaxT_Service_Flow* 				service_flow_ptr; 
	Boolean								is_admitted; 
	
	/* Next is for UGS only, NIL for other connections  */
	/* The "ugs_injector" is responsible for submitting */
	/* request elements in the staging area of the      */
	/* scheduler, at periodic intervals, independently  */
	/* of any solicitation (e.g. bandwidth requests).   */
	WimaxT_UGS_Request_Injector*		ugs_injector_ptr; 
	
	/* Next is for rtPS, nrtPS only, NIL for all others */
	/* Polls need to be submitted at regular intervals, */
	/* for both rtPS and nrtPS connections. 			*/
	WimaxT_Ps_Poll_Injector*			polls_injector_ptr; 
	
	/* Note: the reason the UGS request and rtPS poll  */
	/* injectors are kept here rather than within the  */
	/* scheduler has to do with the need to remove them*/
	/* selectively, on a per-connection basis, once    */
	/* connection release is implemented. 			   */

	
	/* Last admission attempt time will be used in */
	/* connection release handling. 			   */
	/* 	double					last_admission_attempt_time;  */
	
	
	/* Store the hash key to access the service flow	*/
	/* in the correspondinf hash table.	This is needed	*/
	/* to remove the service flows from the hash 	 	*/
	/* because at the time of removal the flow 			*/
	/* information may be different if the flow is		*/
	/* connected to a different BS (key cannot be build	*/
	/* from the flow membersat time of removal).		*/
	char								key[256];
	
	/* Symbols allocated to this connection by the 		*/
	/* admission control module. This is used to release*/
	/* the connection resources when the connection is 	*/
	/* no longer used.									*/
	int 								adm_ctrl_allocated_symbols;
	
	WimaxT_CID							basic_cid;
	WimaxT_Associated_SS_Info*			ss_info_ptr;
	WimaxT_CID							cid;
	} WimaxT_Admission_Element; 

/* Forward definition */
typedef struct WimaxT_Phy_Profile	WimaxT_Phy_Profile; 

/* Define the type underlying the state information */
/* used by the admission control algorithm in the   */
/* BS. This state should only be modified by the    */
/* admission control function, so that when admission */
/* control is changed, this state can be easily       */
/* changed as well, without modifying any outside     */
/* code. 											  */
typedef struct WimaxT_Admission_State_Info
	{
	/* Use the following 2 counters with variable UL/DL */
	/* or with efficiency-on mechanism (which is in 	*/
	/* effect based on a variable UL/DL assumption). 	*/
	int		num_symbols_per_frame_free; 
	int		num_symbols_per_frame; 
	
	/* Use following 4 counters with fixed UL/DL */
	int		num_symbols_per_ul_free; 
	int 	num_symbols_per_ul; 
	int		num_symbols_per_dl_free; 
	int		num_symbols_per_dl; 

	int		num_symbols_blocked_per_ul;
	int		num_symbols_blocked_per_dl;
	
	/* Keep a separate tally of admitted UGS    */
	/* connections, for the sake of computing   */
	/* a discounted rate in the grant-making    */
	/* mechanism. This is used only with the    */
	/* efficiency-on mechanism. 				*/
	int		total_symbols_ugs; 
	
	/* Discounted Rate for grant -making mechanism */
	/* can be computed by the admission control.   */
	/* The discounted rate is only used with the   */
	/* efficiency-on mechanism. 				   */
	double	discounted_rate; /* in symbols/second  */	

	double	total_capacity_sps;
	
	/* The admitted capacity in symbols per frame.	*/
	/* Updated during admission control and used	*/
	/* in the admission control reports.			*/
	double 	admitted_capacity_spf;
	
	Boolean is_uldl_boundary_variable;
	
	Stathandle	free_capacity_symbols_dl_stathdl;
	Stathandle	free_capacity_symbols_ul_stathdl;
	Stathandle	free_capacity_symbols_all_stathdl;	
	
	const WimaxT_Phy_Profile*	phy_profile_config_ptr;
	} WimaxT_Admission_State_Info; 

/* Defines the MS information that may be shared for HO	*/
/* via the ASN (e.g. NS-to-BS trnasfers.				*/
typedef struct WimaxT_Ms_Shared_Context_Info
	{
	List*				conn_context_info_lptr;
	Evhandle 			destroy_context_evhdl;
	WimaxT_MAC_Address	mac_addr;
	Packet*				buffer_contents_pkptr;
	int					admitted_ul_bw_spf;
	int					admitted_dl_bw_spf;	
	Objid				mac_objid;
	} WimaxT_Ms_Shared_Context_Info;

/* Define a record for keeping track of an SS */
/* currently associated with the BS. A list   */
/* of currently associated SSes is needed,    */
/* in order to send a MAP packet to each in   */
/* the early versions in which the broadcast  */
/* functionality is not available. Also, this */
/* record maintains the basic CID associated  */
/* with the BS-SS pair (which needs to stay   */
/* even after the broadcast functionality     */
/* becomes available). 						  */
struct WimaxT_Associated_SS_Info
	{
	Objid 							ss_mac_objid; /* The MAC objid of the SS */
	int								ss_instrm_index; /* In-stream index of SS */
	WimaxT_CID						basic_cid;    /* Basic CID of the SS 	 */
	WimaxT_Ms_Scan_Mode_State* 		ms_scan_state_ptr;
	WimaxT_Bs_Ms_Ho_State*			ms_ho_state_ptr;		
	WimaxT_Service_Flow*			dl_control_basic_cid_svc_flow_ptr;
	WimaxT_Ms_Shared_Context_Info*		shared_context_info_ptr;	
	char *          ss_name_str; /* Name of the SS           */

	/* Each SS is potentially associated with 2 HARQ handles: transmission/reception.	*/
	HarqT_Handle					harq_transmission_handle;
	HarqT_Handle					harq_reception_handle;
	
	/* Also lists of all HARQ service flows is maintained at the BS.					*/
	List*							harq_ul_service_flow_lptr;
	List*							harq_dl_service_flow_lptr;
	
	/* Finally an array that maintains the list of explicit ack channels.				*/
	int*							harq_explicit_ack_chan_arr;
	
	/* Also 2 arrays that keep inventory of lost HARQ transmissions on both UL and DL.	*/
	int*							harq_lost_ul_transmit_chan_arr;
	int*							harq_lost_dl_transmit_chan_arr;

	/* Store information about the modulation */
	/* and coding for the adaptive service    */
	/* flows between this BS-SS pair          */
	/* The modulation and coding could be     */
	/* different on the uplink and downlink   */
	WimaxT_Modulation_Info *    ul_mod_info_ptr;
	WimaxT_Coding_Info *        ul_coding_info_ptr;
	WimaxT_Modulation_Info *    dl_mod_info_ptr;
	WimaxT_Coding_Info *        dl_coding_info_ptr;

	
	/* Once a CQICH Allocation IE is sent out */
	/* by the BS, the SS assumes that that is */
	/* the slot that will always be used by   */
	/* it for CQICH feedback. Hence the BS    */
	/* needs to remember if a CQICH IE has    */
	/* been sent out to the particular SS     */
	Boolean send_cqi_alloc_ie;

	/* Indicate the frame offset at which the */
	/* CQICH feedback needs to be sent by the */
	/* SS                                     */
	int cqich_frame_offset;

	/* Indicate the reference frame with      */
	/* respect to which the offset was        */
	/* initially determined                   */
	int cqich_ref_frame;

	/* Store the prev_cinr reported during    */
	/* CQICH feedback by the SS               */
	double prev_cinr;

	/* List of all UL/DL svc flows that are   */
	/* between this pair of SS and BS         */
	/* Required for stat updates during AMC   */
	List * ul_svc_flow_lptr;
	List * dl_svc_flow_lptr;
	}; 


/*** End Admission Control Data Structures ****/
/**********************************************/


/**********************************************/
/********* Classifier Data Structures *********/
/**********************************************/
typedef enum WimaxT_Matching_Criterion
	{ 
	WimaxC_SourceIPAddress, 
	WimaxC_DestIPAddress, 
	WimaxC_SourcePort, 
	WimaxC_DestPort, 
	WimaxC_IPTos, 
	WimaxC_MatchAll /* catch-all criterion for default classifier */
	} WimaxT_Matching_Criterion;
	
typedef enum WimaxT_Matching_Operator
	{
	WimaxC_Equals, 
	WimaxC_DoesNotEqual
	} WimaxT_Matching_Operator;

/* Structure used to contain the match information for one classifier */
typedef struct WimaxT_Match_Info
	{
	WimaxT_Matching_Criterion match_criterion; 		/* Enum */
	WimaxT_Matching_Operator  match_operator;   	/* Enum */
	char*					  match_value;	 		/* The actual value */ 	
	} WimaxT_Match_Info;

/* The classifier info is actually a placeholder for */
/* parsing the generic service class information of  */
/* a classifier. There will be two lists (one for each SAP) */
/* having a total of as many elements of type WimaxT_Classifier_Info as there  */
/* are classifiers defined under Classifier Definitions */
typedef struct WimaxT_Classifier_Info
	{
	WimaxT_Match_Info	match_info;
	char*				service_class_name;
	int					class_id;
	} WimaxT_Classifier_Info; 


typedef struct WimaxT_Classifier_Set
	{
	/* List of WimaxT_Classifier_Info elements, by way of */
	/* which a higher-layer packet is mapped to a service */
	/* class name. 										  */
	List* 	 service_class_lptr; /* map higher-layer SDU to service class */
	
	/* Keyed by dest_mac_addr+service_class, this is a hash  */
	/* containing WimaxT_CID elements. We build this hash by */
	/* going down the list of connections in the mux, and    */
	/* inserting one hash element for each connection.       */
    PrgT_Bin_Hash_Table*	to_cid_htbl_ptr; /* map dest MAC + */
											 /* + service class to CID */
	} WimaxT_Classifier_Set; 


/********* End Classifier Data Structures *********/
/**************************************************/



/**********************************************/
/***** Channel Quality Data Structures ********/
/**********************************************/
#define wimax_sup_rx_state_from_data_plane_get(_data_plane_ptr)	((WrlsT_Rx_State_Info*)(_data_plane_ptr->rxv_phy_info_ptr)) 

/* Client module types. These are the client that can */
/* use the measurement module in terms of registering */
/* for notifications                                  */
typedef enum WimaxT_Measurement_Module_Type
    {
	WimaxC_Measurement_Module_Type_Scanning,
	WimaxC_Measurement_Module_Type_AMC
	} WimaxT_Measurement_Module_Type;

/* Indicate the direction in which the threshold is   */
/* crossed                                            */
typedef enum WimaxT_Measurement_Threshold_Direction
    {
	WimaxC_Measurement_Threshold_Direction_Down,
	WimaxC_Measurement_Threshold_Direction_Up
	} WimaxT_Measurement_Threshold_Direction;

/* Measurements. */
typedef enum WimaxT_Measurement_Type
	{
	WimaxC_RSSI = 0, 
	WimaxC_CINR, 
	WimaxC_Number_of_Measurements /* always keep last */
	} WimaxT_Measurement_Type;

/* All the values related to maintaing the measurements */
/* current are contained in this data structure type.	*/			
typedef struct WimaxT_Measurement_State
	{
	double 				avg;  		/* E[X] 	*/
	double				sq_avg; 	/* E[X^2] 	*/	
	double				avg_db;
	double				stdev; 
	double				alpha; 
	double			    last_timestamp; /* reset to WIMAXC_TIMESTAMP_INVALID */
	int					key;
	} WimaxT_Measurement_State; 

/* All the values related to notifying a registered 	*/
/* client of any remarkable changes in the measurements */
/* are contained in this data structure type. 			*/
typedef struct WimaxT_Notification_State 
	{
	void*				client_state_ptr; 
	double				threshold; 
	Boolean 			is_enabled; /* flag to disable notification temporarily */
	Prohandle 			client_process_hdl; 
	Evhandle			notify_evh;
	Objid				client_mod_objid;
	WimaxT_Measurement_Module_Type mod_type;
	WimaxT_Measurement_Threshold_Direction threshold_direction;
	} WimaxT_Notification_State; 

/* Data structure containing all the channel quality measurements, */
/* as well as state needed to notify clients of significant        */
/* changes to the smoothed estimator of certain measurements. 	   */
/* Instances of this type are kept in hashes in the receiver state */
/* pointers set on the receiver objects. On the SS, the states are */
/* kept on a per-BS (per group id) basis, whereas on the BS, the   */
/* states are kept on a per SS (per SS MAC objid) basis. 		   */
typedef struct WimaxT_Measurement_Entity
	{
	/* State to maintain running average of measurements. */
	WimaxT_Measurement_State* 		measure_state_ptr; 
	
	/* List to maintain the client handle, used to notify  */
	/* the client whenever a significant change in the     */
	/* measurement values occurs. 						   */
	/* Since multiple client can be registered, this has to*/
	/* be a list                                           */
	List *                          notify_state_lptr; /* List of  WimaxT_Notification_State */
	} WimaxT_Measurement_Entity; 

typedef struct WimaxT_Ms_AMC_State
	{
	WimaxT_Measurement_Threshold_Direction threshold_direction;
	int ss_mac_objid;
	} WimaxT_Ms_AMC_State;

/******* End Channel Quality Data Structures ******/
/**************************************************/


/*************************************************/
/******** Ranging-related Data Structures ********/
/*************************************************/

/* Type used to set the "Ranging code attributes" */
/* field inside the RNG-RSP packet. This field is */
/* used to determine whether the RNG-RSP sent on  */
/* the Initial Ranging connection is related to a */
/* a specific CDMA transmission. OFDMA-only. 	  */
/* See Table 369 of the Standard for details.     */
typedef struct WimaxT_Ranging_Code_Attributes
	{
	int					symbol_index; 
	int 				subch_index; 
	int					cdma_code;
	unsigned int	 	cdma_frame_number; 
	} WimaxT_Ranging_Code_Attributes; 

/* Type used to set the Status in the RNG-RSP */
typedef enum WimaxT_Ranging_Status
	{
	WimaxC_Ranging_Success, 
	WimaxC_Ranging_Continue,
	WimaxC_Ranging_Ignore, /* ignore, in case the rsp is not for this SS */
	WimaxC_Ranging_Abort
	} WimaxT_Ranging_Status; 


/******* Ranging-related Data Structures **********/
/**************************************************/


/**************************************************/
/****** BS Service Scheduler Data Structures ******/

/* Internal IDs for the managment modules when using	*/
/* the cotnrol broadcast connection.					*/
typedef enum
	{
	WimaxC_None			= -1,
	WimaxC_Mob_Nbr_Adv	=	0,
	WimaxC_Mob_Scn,			
	WimaxC_Mob_Ho			
	} WimaxT_Mgmt_Module_Id;

	
typedef struct
	{
	void* 	module_ptr;
	int		module_id;
	} WimaxT_Mgmt_Module_Info;

/* Hash table use by the schduler for quick access 	*/
/* to the polling service queues via connection		*/
/* ID key.											*/
typedef PrgT_Bin_Hash_Table	WimaxT_Polling_Service_Hash_Table;
	
typedef struct WimaxT_Request_Element
	{
	int			bwr_size_bits;
	int			bwr_size_symbols;	
	WimaxT_CID 	conn_id;
	WimaxT_CID	basic_conn_id;  /* needed for GPSS */
	Objid		source_module_objid;
	double		transmission_delay;
	
	/* If the purpose is CDMA Alloc, */
	/* the CDMA code and slot coord. */
	/* are also set. 				 */
	WimaxT_Request_Purpose 	purpose;
	int						cdma_code;

	/* UL or DL */
	WimaxT_Region		   	region;
	WimaxT_Service_Flow*    service_flow_ptr;
	List*					extra_info_ptr;
	WimaxT_Mgmt_Module_Info	mgmt_info;
	
	int						harq_channel; /* If this request element represents retransmission, we need to know for which channel.	*/
	} WimaxT_Request_Element;

typedef struct WimaxT_Polling_Service_Queue
	{
	OmsT_Buffer_Handle		buffer;
	int						deficit_counter;
	int						min_reserved_traffic_rate;
	int						weight;
	int						conn_id;
	int						q_idx;
	Objid					source_module_id;
	WimaxT_Scheduling_Type	scheduling_type;
	int						num_harq_retransmit_req; 	/* This field stores the number of HARQ retransmission requests present in this queue.	*/
														/* The enqueue operation is O(1) with this field.										*/		
	int						total_requirements_bytes;
	} WimaxT_Polling_Service_Queue;

typedef struct WimaxT_Best_Effort_Queue
	{
	OmsT_Buffer_Handle		buffer;
	int						conn_id;
	int						q_idx;
	Objid					source_module_id;
	WimaxT_Scheduling_Type	scheduling_type;
	int						num_harq_retransmit_req; 	/* This field stores the number of HARQ retransmission requests present in this queue.	*/
														/* The enqueue operation is O(1) with this field.										*/
	int						total_requirements_bytes;
	}	WimaxT_Best_Effort_Queue;							

/* Grants queue handler definition.					*/
typedef struct WimaxT_PS_Requests_Queue_Handle
	{
	/* Array of queues for grants/requests assigned	*/
	/* to rtPS and nrtPS scheduling class.			*/
	List*									polling_service_q_lptr;

	/* Hash table for quick access to rtPS and nrtPS	*/
	/* queues via connection ID key.					*/
	WimaxT_Polling_Service_Hash_Table*		polling_service_q_hashtbl_ptr;			
	
	/* Index of the currently serviced queue (nrtPS/rtPS).	*/
	int										current_q_idx;

	/* Indication of the total minimum reserved rate for all PS queues.	*/
	int										total_min_reserved_traffic_rate;
	} WimaxT_PS_Requests_Queue_Handle;

typedef struct WimaxT_BE_Requests_Queue_Handle
	{
	/* Array of queues for grants/requests assigned	*/
	/* to BE scheduling class.						*/
	List*									be_service_q_lptr;

	/* Hash table for quick access to BE				*/
	/* queues via connection ID key.					*/
	WimaxT_Polling_Service_Hash_Table*		be_service_q_hashtbl_ptr;			

	/* Index of the currently serviced queue (BE).		*/
	int										current_q_idx;
	} WimaxT_BE_Requests_Queue_Handle;


/* Staging buffer is used to accumulate periodic */
/* request elements that do not arrive via the   */
/* the usual bandwidth request mechanism, e.g.   */
/* UGS, polls etc. 								 */
typedef struct WimaxT_Bs_Sched_Staging_Buffer
	{
	int			total_symbols; 	   /* total accumulated, in symbols */
	int			num_request_elems; /* size of list */
	List*		bw_req_elem_lptr;  /* list of WimaxT_Request_Element */
	List*		ugs_bw_req_elem_lptr; /* list used to store UGS injections	*/
	} WimaxT_Bs_Sched_Staging_Buffer; 

/* This defines the state used on per rtPS, nrtPS */
/* connection to periodically inject bandwidth    */
/* requests. 									  */
struct WimaxT_Ps_Poll_Injector
	{
	WimaxT_Bs_Sched_Staging_Buffer*		staging_buffer_ptr; 
	double								period; 
	WimaxT_Service_Flow*				service_flow_ptr; 
	Evhandle							inject_evhandle; 
	WimaxT_Associated_SS_Info*			ss_info_ptr;
	}; 

/* This defines the state used on a per UGS */
/* connection basis to periodically inject  */
/* bandwidth requests. 						*/
struct WimaxT_UGS_Request_Injector
	{
	WimaxT_Bs_Sched_Staging_Buffer*		staging_buffer_ptr; 
	double								bwr_symbols; 
	double								bwr_bits;
	double								period; 
	WimaxT_Service_Flow*				service_flow_ptr;
	Evhandle							inject_evhandle; 
	Boolean								is_downlink;
	WimaxT_Associated_SS_Info*			ss_info_ptr;
	int									harq_channel;
	}; 


/* Main data structure representing the */
/* scheduler in a BS node.				*/
typedef struct WimaxT_Bs_Scheduler_Handle
	{
	/* Parent buffer pool for all queues in the 	*/
	/* scheduler system.							*/
	OmsT_Buffer_Pool_Handle					parent_queue_pool_handle;
	
	/* Queue pool defined for the polling services	*/
	/* categories: rtPS and nrtPS.					*/
	OmsT_Buffer_Pool_Handle					polling_service_queue_pool_handle;	
	
	/* Queue pool defined for the BE services.		*/
	OmsT_Buffer_Pool_Handle					be_service_queue_pool_handle;	

	/* Handler for the grants managde by the scheduler */
	/* for rtPS, and nrtPS queues.						*/
	WimaxT_PS_Requests_Queue_Handle			ps_bw_requests_queue_hdl;
	
	/* Similar handle for the BE queues.				*/
	WimaxT_BE_Requests_Queue_Handle			be_bw_requests_queue_hdl;
	
	/* Each UL sub-frame contains space reserved for contention.   */
	/* This space is created every frame, always in the same 	   */
	/* designated area of the frame. Because this space is present */
	/* in every MAP, we refer to it as "perennial overhead". This  */
	/* overhead has to be put in the MAP before any other requests */
	/* from the staging buffer or from the scheduler. 			   */
	/* In general this list can be used to keep all kind of fixed  */
	/* overhead that has to be delivered to the MAC for a specific */
	/* function in a specific area of every MAP. 				   */
	/* The list contains ready-made IEs, that fence out the speci- */
	/* fic area needed, and that set the special purpose for using */
	/* this area in the 'purpose' field of the WimaxT_IE type. 	   */
	List* 	perennial_overhead_lptr; /* list of fixed overheads, each frame  */ 

	WimaxT_Bs_Sched_Staging_Buffer*			staging_buffer_ptr; 
		
	/* Flag to indicate if bandwidth request processing is in progress. Only used in efficiency mode.	*/
	Boolean									active_service_f;
	} WimaxT_Bs_Scheduler_Handle;


/**********************************************/
/********* Multiplexer Data Structures ********/
/**********************************************/

/* Shaper used on each connection in the data plane */
/* Shaping is used to abide by QoS params, such as  */
/* the Max Traffic Burst.							*/
typedef struct WimaxT_Shaper
	{	
	int			max_burst_in_bytes;
	double		max_sust_rate_in_bps;		/* Service Rate (bps) = symbol rate * modulation */

	/* When the flag FALSE status expires, (Outstanding - Max) are sent   */
	/* automatically to the queue. And Outstanding is set to zero, bypass */
	/* is set to TRUE.													  */
	Boolean	bypass_shaper; 
	List*   pk_queue; 
	} WimaxT_Shaper;	

/* Used for fragmentation.								*/
typedef struct WimaxT_Seg_Buffer
	{
	Sbhandle		buffer_sbhdl;
	int				rem_size; 	/* size in bits */
	int				tally_bits; /* bits for aggregate bandwidth requests */ 
	} WimaxT_Seg_Buffer;

/* Queue used on each connection; its output goes to the serializer */
typedef struct WimaxT_Conn_Queue
	{	
	OmsT_Buffer_Handle	buffer;
	
	double	weight;
	
	/* The modeling of UGS queues is very different from the rest */
	/* (rtPS, nrtPS, BE). The service of UGS queues is driven by  */
	/* the assigned rate, and does not depend on the existence of */
	/* external triggers such as bandwidth grants. Thus, an UGS   */
	/* queue must be able to schedule its own service over time,  */
	/* as packets arrive. 										  */
	/** Begin UGS queue settings **/
	Evhandle		pending_service_evh; /* handle to service procedure interrupt  */
	int				ugs_service_rate_bps;/* rate of service, MAC overhead included */
	/** End UGS queue settings **/
	
	/* Segmentation buffer. Used for fragmentation/packing of 	*/
	/* SDUs.													*/
	WimaxT_Seg_Buffer*	seg_buffer_ptr; 
	
	WimaxT_Arq_Sdu_Number	last_pdu_seq_number_sent;
	
	} WimaxT_Conn_Queue; 

typedef struct WimaxT_Bw_Req_Queue
	{
	/* Queue of bandwidth requests. */
	List*		br_queue;
	
	/* For BE connections, that do not get    */
	/* dedicated polls for sending their      */
	/* requests, there is no poll rate. In    */
	/* that case, we model the delay of       */
	/* getting these bandwidth requests across*/
	/* to the BS via contention area of the   */
	/* frame by sampling a random outcome from*/
	/* an appropriately parametrized probability */
	/* density function. 						 */
	
	/* Both cases (nrt/rtPS and BE) point to  */
	/* the common idea of maintaining a       */
	/* service delay to be incurred by each   */
	/* bandwidth request served from this     */
	/* queue. The service_delay will contain  */
	/* all components in a bw. req. delay     */
	/* that can be pre-computed.			  */
	double		service_delay;
	
	/* The duration of a slot, i.e. transmission   */
	/* delay of a bandwidth request. This duration */
	/* varies with the PHY capacity and also with  */
	/* the type of PHY (SC or OFDMA). We will 	   */
	/* compute the duration in one of the places.  */
	double		duration_slot; 
	
	/* Event handle to procedure call interrupt */
	/* used in serving the bandwidth requests.  */
	Evhandle	pending_service_evh; 

	} WimaxT_Bw_Req_Queue;

/* Structure within a queue of bandwidth request   */
typedef struct WimaxT_Bw_Req_Queue_Elem
	{
	WimaxT_CID			cid;
	int backoff_window;
	int tx_opp_wait;
	int ul_map_wait;
	int num_retries;
	double bw_req_size;
	WimaxT_Ranging_Code_Attributes * cdma_attrs_ptr;
	} WimaxT_Bw_Req_Queue_Elem;

/* Used to keep track of the BW resources needed 	*/
/* by a connection that uses BE requests.			*/
typedef struct WimaxT_Bw_Req_Conn_Requirements
	{
	int			total_bw_required_bytes;
	int			last_bw_requested_bytes;
	double		bw_req_period_sec;
	int			last_bw_granted_bytes;
	Boolean		blocked;
	} WimaxT_Bw_Req_Conn_Requirements;

#define wimax_sup_be_conn_bw_req_blocked(_sq_elem_ptr) (_sq_elem_ptr->bw_requirements_ptr->blocked)
#define wimax_sup_be_conn_bw_req_block_set(_sq_elem_ptr) (_sq_elem_ptr->bw_requirements_ptr->blocked = OPC_TRUE)
#define wimax_sup_be_conn_bw_req_block_unset(_sq_elem_ptr) (_sq_elem_ptr->bw_requirements_ptr->blocked = OPC_FALSE)	

/* Used to keep track of which BE connection is the	*/
/* next in line to send a BW request. This is done 	*/
/* in a simple round-robin. 						*/
/* Notice that contenciton and backoff may override */
/* this order.										*/
typedef struct WimaxT_Ss_Be_Bw_Req_Scheduler
	{
	List* 	bw_req_requirements_lptr;
	int		next_conn_index;
	int		conn_count;
	} WimaxT_Ss_Be_Bw_Req_Scheduler;

/* Hash key to classifier elements.				*/
typedef struct WimaxT_Classifier_Hash_Key
	{
	int	class_id;
	int	dest_mac_addr;	
	} WimaxT_Classifier_Hash_Key;

struct WimaxT_Shaper_Queue_Elem
	{
	WimaxT_Shaper*			shaper_ptr; 
	WimaxT_Conn_Queue*		queue_ptr; 
	
	/* Besides a shaper and a data packet queue,*/
	/* rtPS, nrtPS and BE connections have      */
	/* queues for queuing up bandwidth requests.*/
	/* The nrtPS and rtPS flows each points to  */
	/* a different queue for bandwidth requests.*/
	/* By contrast, all BE flows point to one   */
	/* and the same queue for all bandwidth     */
	/* requests. The bandwidth requests queues 	*/
	/* are only available in the UL. The DL does*/
	/* not need to queue up bandwidth requests  */
	/* and serve them at a certain rate. 		*/
	WimaxT_Bw_Req_Queue*		bw_req_queue_ptr; 
	
	WimaxT_Bw_Req_Conn_Requirements* bw_requirements_ptr;
	
	/* Keep a reference to the service flow */
	/* Associated with this queue. This is  */
	/* needed for the dequeue discipline.   */
	WimaxT_Service_Flow*	service_flow_ptr; 
	
	/* The handle for the idle timer of a connection */
	/* belongs here in the data plane. Once the idle */
	/* timer expires, the space taken for the conn.  */
	/* can be reused in admission control. 			 */
	Evhandle				idle_expiry_handle; 
	
	Boolean					is_active;   /* The connection may be temporarily inactive.It falls */
										 /* from active into inactive, any time the idle timer  */
										 /* expires. If the connection becomes inactive, the    */
										 /* bandwidth reserved for it is taken away and used to */
										 /* admit other flows within the PHY capacity. However, */
										 /* the data plane conduit is still preserved, in case  */
										 /* the connection comes back again. 					*/
	
	Boolean					is_disabled; /* A flag can disable this shaper-queue elem    */
										 /* for a roaming SS. Flag reset when SS returns */
	
	/* ARq TX Module.					*/
	WimaxT_Arq_Tx_Module_Data*		arq_tx_module_data_ptr;	

	/* Access to the SS record.			*/	
	WimaxT_Associated_SS_Info*	ss_info_ptr;	
	
	/* Basic CID and CID				*/
	WimaxT_CID			basic_cid;
	WimaxT_CID			cid;	
	
	/*Classifier hash key.				*/
	WimaxT_Classifier_Hash_Key		class_key;
	}; 


typedef struct WimaxT_Multiplexer
	{
	PrgT_Bin_Hash_Table*	    per_cid_index_hashtbl_ptr; /* CID to WimaxT_Shaper_Queue_Elem ptr */

	WimaxT_Shaper_Queue_Elem**	access_index;  /* Temporary index for O(1) access to       */
											   /* queues in the order of servicing. This     */
											   /* may not be used if the dequeue discipline  */
											   /* is too dynamic to boil down to a fixed     */
											   /* service order for an unchanged set of CIDs */
	
	List*   shaper_queue_elems_lptr;  /* List of elements made up of a shaper and queue     */
									  /* Elements are added to this list, in the order of   */
									  /* queue establishment.								*/

	WimaxT_Shaper_Queue_Elem*  broadcast_sq_elem_ptr; /* There is only one broadcast 	*/
									  /* connection starting from this mux. 		    */
	
	WimaxT_Bw_Req_Queue*		be_common_bw_req_queue_ptr; /* We maintain a common queue    */
										/* for bandwidth requests of all BE connections. All */
										/* the per-connection bandwidth request queues of    */
	                                    /* the BE connections will point to this queue.      */ 

	/* Number of packets awaiting service   */
	/* across all the per-connection queues */
	int		num_packets; 
	
	int (*dequeue_discipline_func) (void* serializer_ptr, void* state_ptr); /* Function to  */
																   /* determine which list  */
														           /* index is served next. */
	/* The state to be built by the dequeue discipline could be the access_index. */
	} WimaxT_Multiplexer; 

/********* End Multiplexer Data Structures *********/
/***************************************************/


/************************************************/
/********* Demultiplexer Data Structures ********/
/************************************************/

/* The demultiplexer is placed in the data plane */
/* of the MAC on the receive node. It helps      */
/* direct the packet onto the inverse functions  */
/* corresponding to the functions applied to the */
/* packet on the sending side. The demultiplexer */
/* should use CID as a discriminator to direct   */
/* packet onto such functions as inverse Payload */
/* Header Suppression, or onto the right higher  */
/* layer SAP (ATM or IP). 						 */

/* This structure hold all entities needed at the 	*/
/* receiver's side for packet reception.		 	*/
typedef struct WimaxT_Receiver_Conn_Element
	{
	/* Keep a reference to the service flow */
	WimaxT_Service_Flow*	service_flow_ptr; 
	
	/* Reassembly buffer. Used for reassembly of 	*/
	/* SDUs. That were fragmented/packed at the Tx.	*/
	Sbhandle		 reassembly_buffer;
	
	/* ARq RX Module.					*/
	WimaxT_Arq_Rx_Module_Data*	arq_rx_module_data_ptr;						
	
	/* Basic CID and CID				*/
	WimaxT_CID			basic_cid;
	WimaxT_CID			cid;	
	} WimaxT_Receiver_Conn_Element;

/* The demultiplexer structure is not needed for now. */
/* However, it may be needed later to demultiplex the */
/* arriving MAC packets to CID-specific functions.    */
typedef struct WimaxT_Demultiplexer
	{
	/* Used to search receiver connection entities	*/
	/* at the end side of each flow/connection.		*/
	/* CID to WimaxT_Receiver_Conn_Element ptr 		*/
	PrgT_Bin_Hash_Table*	    per_cid_index_hashtbl_ptr; 
	
	/* Used to keep all the receiver connection */
	/* entities eligible for de-allocation if   */
	/* the node moves. 							*/
	List*						rx_conn_elems_lptr;  /* list of WimaxT_Receiver_Conn_Element */ 
	} WimaxT_Demultiplexer;

/******** End Demultiplexer Data Structures *******/
/**************************************************/


/************************************************/
/************** MAP Data Structures *************/
/************************************************/

/* Data structure carrying the MAP information. */
/* A pointer to it is carried in the MAP packet.*/
typedef struct WimaxT_Map
	{
	WimaxT_Region	type; /* UL or DL */

	/* A unique identifier of the BS. */
	/* This is needed because there   */
	/* are as many MAPs as BSs in the */
	/* network. 					  */
	WimaxT_BS_ID		bsid;
	
	/* Offset in time from beginning */
	/* of the frame when the space   */
	/* mapped by this MAP begins. 	 */  
	double		start_offset; 
	
	/* Duration in symbols of the space */
	/* covered by this MAP. 			*/
	int			duration_symbols; 
	
	/* Map size in symbols, used to 	*/
	/* model the size of the MAP packet */
	int 		size_symbols; 
	
	/* Number of Information Elements */
	/* contained in this MAP. 		  */
	int 		num_ie; 
	
	/* hash of IEs keyed for fast */
	/* lookup by CID and purpose  */
	/* of IE (e.g. data, poll)    */
	PrgT_Bin_Hash_Table*	hash_ptr; 
	} WimaxT_Map; 

typedef struct WimaxT_Map_Hash_Key
	{
	int	cid;
	int	purpose;	
	} WimaxT_Map_Hash_Key;

/* Definition for the Information Element. */
/* A set of information elements make up   */
/* the MAP. 							   */
typedef struct WimaxT_IE
	{
	/* Type of dimensions pointer - one */
	/* of three possible types. 		*/
	WimaxT_IE_Dim_Type		dimension_type; 
	/* Specify dimensions of the burst  */
	/* referred to by this IE. 			*/
	void*					dimensions_ptr; 
	
	/* Set to basic CID for the GPSS IEs */
	/* aggregating several connection IEs*/
	WimaxT_CID				cid; 
	
	/* Reference to the request element that */
	/* resulted in the generation of this IE.*/
	/* This reference will be used to free   */
	/* the request element once it reaches   */
	/* the data plane that originated the    */
	/* request in the first place. 			 */
	WimaxT_Request_Element*	req_elem_ptr;  
	
	/* Distinguish between data, poll etc */
	/* If the purpose is set to CDMA Alloc*/
	/* IE, the code is inside the req_elem*/
	WimaxT_Request_Purpose	purpose; 
	
	/* Used to carry implementation-specific */
	/* information, i.e. something needed to */
	/* make simulation more efficient. 		 */
	void* 					extra_info_ptr; 

	/* Introduce the size of the IE in bits, 	*/
	/* contributing to the length of the MAP.	*/
	/* Each IE can have a different size,		*/
	/* depending on its type. IE sizes are 		*/
	/* defined in this file as WIMAXC_IE_*.     */
	int						size_bits; 
	
	/* HARQ specific information in this IE.	*/
	WimaxT_Harq_IE_Info*	harq_info_ptr;

	/* Indicate the frame offset that will be   */
    /* used by the SS to determine the frame in */
	/* which it is supposed to send the CQI     */
	/* feedback to the BS                       */
	int cqich_frame_offset;
	
	/* Indicate CQICH period for the SS         */
	int cqi_period;
	} WimaxT_IE; 


/* Definition for an IE dimension type */
/* typically used in Single Carrier,   */
/* because it is uni-dimensionally     */
/* defined as an interval on the time  */
/* axis: (start, duration). 		   */
typedef struct WimaxT_IE_Dim_Type1
	{
	double		start_seconds; /* relative to beginning of frame */
	int			start_symbol;  /* relative to beginning of subframe */
	int			duration_symbols; 
	} WimaxT_IE_Dim_Type1; 


/* Definition for an IE dimension type 	*/
/* typically used in OFDMA downlink, 	*/
/* because it is a two-dimensional 		*/
/* rectangle of type: 				   	*/
/* (start_x, start_y, delta_x, delta_y)	*/
/* where the x-coordinate is time in	*/
/* symbols, the y-coordinate is freq'ncy*/
/* in subchannels. 						*/
typedef struct WimaxT_IE_Dim_Type2
	{
	double		start_seconds; /* relative to beginning of frame */
	int			start_symbol; /* relative to beginning of subframe */
	int			start_subchannel; 
	int			duration_symbols; 
	int			duration_subchannels; 
	} WimaxT_IE_Dim_Type2;


/* Definition for an IE dimension type	*/
/* typically used in OFDMA uplink, 		*/
/* because it describes a 1-dimensional */
/* interval that wraps in frequency to  */
/* new subchannel whenever it hits the  */
/* end of channel boundary, until it    */
/* exhaust a certain duration in symbols*/
typedef struct WimaxT_IE_Dim_Type3
	{
	double 		start_seconds; /* relative to beginning of frame */
	int			start_symbol; /* relative to beginning of subframe */
	int			start_subchannel; 
	int			duration_symbols; 
	int			allocated_subchannels; 
	} WimaxT_IE_Dim_Type3; 

/* A special structure to hold information of "sub-bursts"		*/
/* in a rectangular OFDMA DL burst. Each subburst represents 	*/
/* a CID (connection) and a single MAC PDU.						*/
/* Due to fundamental limitations in multicarrier pipeline calculations,*/
/* unless any burst is perfectly rectangular, accuracy is lost.	*/
/* Such loss of accuracy can severely impact subbursts and hence	*/
/* we are going to break each subburst into (at most 3) rectangles	*/
/* Each rectangle is an OPNET packet fragment. This does not impact	*/
/* results as a packet is considered received if all fragments are	*/
/* received. Breaking a subburst into perfectly rectangular	fragments	*/
/* greatly improves accuracy of pipeline intereference calculations.	*/
typedef struct WimaxT_Sim_Fragment
	{
	/* First store the subchannel information		*/
	/* each fragment has contiguous subchannels		*/
	int						start_subchannel;
	int						allocated_subchannels;

	/* Now store the symbol information.			*/
	/* Symbols are contiguous as well.				*/
	int						start_symbol;
	int						allocated_symbols;
	
	/* Finally we need to store the actual time for the start of this subburst	*/
	/* We also store the transmission delay information.						*/
	double 					start_seconds; 
	double					transmission_delay;
	} WimaxT_Sim_Fragment;

/* Definition of an IE dimension type	*/
/* used for OFDMA downlink "subbursts	*/
/* within the dim2 burst (rectangle)	*/
typedef struct WimaxT_IE_Dim_Type4
	{
	int						duration_symbols; 
	int						num_opnet_pkts; /* This represents the number of rectangular bursts that make up the MAC PDU	*/
	int						num_sdu_merged; /* This represents the number of MAC SDUs that make up this MAC PDU	*/
											/* This knowledge is important to handle the special condition of adding 2 subheaders from 0 when the second SDU is merged in first one.	*/
	WimaxT_Sim_Fragment* 	sim_pk_frag_info; 
	} WimaxT_IE_Dim_Type4; 


/*********** End MAP Data Structures **************/
/**************************************************/

/***************************************************/
/******** Parent-to-child Data Structures **********/
/***************************************************/

/* The following defines a data structure for keeping */
/* track of the packet servicing interrupts at the    */
/* MAC queues for outgoing connections (inside the    */
/* multiplexer). 									  */
typedef struct WimaxT_MAC_Service_Intrpt_Info
	{
	/* Time at which the interrupt for the service */
	/* of a packet at the head of a MAC queue was  */
	/* scheduled. This is the time at which the    */
	/* packet service starts. 					   */
	double 		scheduled_at_time;
	
	/* The packet service ends at the time the 	     */
	/* scheduled interrupt happens. At that time,    */
	/* we direct-deliver (instantenously) the packet */ 
	/* whose service time elapsed. 					 */
	 
	/* Rates are needed in case we take into account */
	/* an increase in service rate that happens      */
	/* during the service time of a packet. This can */
	/* occur if a bandwidth grant is made while the  */
	/* packet started service. For now, we do not    */
	/* implement this improvement. 					 */
	
	/* Rate of service at the time transmission started */
	double		initial_overall_mac_rate_bps;  
	/* Rate of service at the current time (during in   */
	/* an interrupt notifying of an increase in service */
	/* rate due to a bandwidth grant). 					*/
	
	/* CID of the connection whose packet is currently */
	/* in service at the head of a MAC queue.          */
	WimaxT_CID  under_service_cid; 
	
	/* Event handle of the current packet delivery    */
	/* event. The packet is delivered instantenously  */
	/* at the time when it finishes being serviced at */
	/* MAC service rate. 						      */
	Evhandle 	ev_handle; 
	} WimaxT_MAC_Service_Intrpt_Info; 


/* This defines the structure of the parent-to-child */
/* memory area used to communicate between the root  */
/* Wimax MAC process and the control child process.  */
struct WimaxT_Data_Plane_Config
	{
	/*********** Control Plane Structures ***********/
	
	/* The current backoff state between an SS and */
	/* its serving BS. This is set to a non-NIL    */
	/* value only if the data plane belongs to an  */
	/* SS. 										   */
	WimaxT_Ranging_State*		serving_bs_ranging_state_ptr; 
	
	/* The UL and DL service flows allocated for   */
	/* Initial Ranging are kept at the top level   */
	/* of the control plane, for ease of access.   */
	WimaxT_Service_Flow*		dl_initial_rng_svc_flow_ptr; 
	WimaxT_Service_Flow*		ul_initial_rng_svc_flow_ptr; 
	
	WimaxT_Service_Flow*		dl_control_bcast_svc_flow_ptr; 
	
	/* Basic CID service flow is not stored in the 	*/
	/* hash with data flows. It is kept separate 	*/
	/* since is has to be destroyed and recreated	*/
	/* every time the MS moves into a new serving BS*/
	WimaxT_Service_Flow*		ul_control_basic_cid_svc_flow_ptr; 

	/* Uplink Flows are parsed from the attributes */
	/* at the SS and kept a hash keyed by SFID.    */
	/* This is done to enable fast access by SFID, */
	/* once the DSA-RSP comes from the BS for a    */
	/* flow of given SFID. 						   */
	PrgT_String_Hash_Table* 	ul_svc_flows_hash_ptr; 
	
	/* Downlink Flows */
	/* Same remarks about a hash keyed by SFID apply */
	/* to the downlink flows. Moreover, the reason   */
	/* the uplink and downlink flows are kept separa-*/
	/* tely is to enable easy looping over uplink    */
	/* or downlink only. 							 */
	PrgT_String_Hash_Table*		dl_svc_flows_hash_ptr; 
	
	/* CID-keyed hash used in the BS for the purpose of   */ 
	/* admission control. This hash is not used in the SS.*/
	/* The hash should have two keys that are isomorphic, */
	/* i.e. related by a one-to-one mapping. The two keys:*/
	/* 1. Pair (SFID, SS MAC Address)					  */
	/* 2. CID											  */
	/* The first key is used when the flows arrive at the */
	/* BS carried in DSA messages originated at the SS.   */
	/* The second key (by CID) is used after BS assigns a */
	/* CID to the service flow. 						  */	
	PrgT_String_Hash_Table*	admission_control_flow_hash_ptr; 
	
	/* Keep track of the set of SS associated with the BS. */
	/* This is done for the purpose of assigning a basic   */
	/* CID for each associated SS. Also, this is used for  */
	/* relaying MAP information, in those versions of the  */
	/* Wimax model, in which broadcast is not supported.   */
	/* The "PrgT_Mapping_Handle" gives O(log n) retrieval, */
	/* based on keys. 									   */
	/* Key: SS MAC module objid 						   */
	/* Value: Basic CID									   */
	PrgT_Bin_Hash_Table* 		associated_ss_hash_ptr; 

	/* Admission control elements are also stored in a		*/
	/* list for sequential access.							*/
	List*					admission_control_flow_lptr;
	
	/* Admission control state.								*/
	WimaxT_Admission_State_Info* admission_state_ptr;
	
	/* All MAC parameters that change when the serving BS */
	/* changes are pointed to from here. This allows for  */
	/* any decision to change the BS taken in the SS      */
	/* control plane to be transparent to the SS data     */
	/* plane, in the sense that both SS contexts(data and */
	/* control) will always access the latest information */
	/* from this member, without keeping other BS state.  */
	WimaxT_BS_Params*		bs_params_ptr; 
	
	/* Mobility parameters for BS node.						*/
	WimaxT_Bs_Mobility_Config*	bs_mobility_config_ptr;
	
	/* Mobility parameters for MS node.						*/
	WimaxT_Ms_Mobility_Config*	ms_mobility_config_ptr;
	
	/* Associated HARQ transmission/reception handles: 		*/
	/* These are only set for SS if it has HARQ flows.		*/
	HarqT_Handle				harq_transmission_handle;
	HarqT_Handle				harq_reception_handle;	
	
	/*********** Data Plane Structures *****************/
	
	/* The data plane contains a mux, a demux and      */
	/* classifiers. These are the pieces that are      */
	/* modified by the control plane, and through      */
	/* which data flows in the data plane. They are    */
	/* included in this area accesible to both control */
	/* and data plane. 								   */
	WimaxT_Multiplexer*		mux_ptr; 

	WimaxT_Demultiplexer*	demux_ptr;
	
	/* A demultiplexer would be added here. It is not */
	/* needed in Version1. 							  */
	
	WimaxT_Classifier_Set*  classif_set_ptr; 
	
	WimaxT_Bs_Scheduler_Handle*	ul_bwr_scheduler_hdlptr;
	WimaxT_Bs_Scheduler_Handle*	dl_bwr_scheduler_hdlptr;
	
	/* The pending interrupt for packet service at the */
	/* MAC layer. 									   */
	WimaxT_MAC_Service_Intrpt_Info*	service_intrpt_ptr; 
	
	/* Parent buffer pool for all data buffers in the 	*/
	/* MAC.												*/
	OmsT_Buffer_Pool_Handle	parent_data_buffer_pool_handle;
	
	/* Buffer data subpools for spcific schduling types	*/
	/* in the MAC.										*/
	/* The pool array is index by:						*/
	/*		WimaxC_UGS  								*/ 
	/*  	WimaxC_rtPS									*/
	/* 		WimaxC_nrtPS								*/	
	/* 		WimaxC_Best_Effort							*/
	OmsT_Buffer_Pool_Handle	data_buffer_subpool_handle [WIMAXC_SCHED_TYPES_NUMBER];

	/* To display node information.						*/
	char					node_name_str[512];
	/* Note: the BS name is moved inside the bs_params_ptr 	*/
	/* member of this very structure. 					   	*/							
	/* char					bs_name_str[512]; 				*/
	
	/* Per node data traffic statistics.				*/
	Stathandle				node_load_bps_stathdl;
	Stathandle				node_load_pps_stathdl;
	Stathandle				node_traffic_sent_bps_stathdl;
	Stathandle				node_traffic_sent_pps_stathdl;
	Stathandle				node_traffic_received_bps_stathdl;
	Stathandle				node_traffic_received_pps_stathdl;
	Stathandle				node_data_dropped_bps_stathdl;	
	Stathandle				node_data_dropped_pps_stathdl;	
	Stathandle				node_throughput_bps_stathdl;		
	Stathandle				node_throughput_pps_stathdl;	
	Stathandle				node_mac_delay_sec_stathdl;	
	
	/* Other statistics.								*/
	Stathandle				serving_bs_id_stathdl;
	
	/* The full PHY rate in symbols per second needs to */
	/* be accessible through this type, in order to pre-*/
	/* compute transmission delay components in the     */
	/* bandwidth request delay. 						*/
	double				    phy_rate_sps; 

	/* MAC role.										*/
	WimaxT_Mac_Role			node_mac_role;
	
	/* Process handler for the control plane.			*/
	Prohandle				node_mac_prohdl;
	
	/* Transmitter information. 						*/
	void*	txm_phy_info_ptr; 
	/* Receiver information								*/
	void*	rxv_phy_info_ptr; 
	
	WimaxT_CID				basic_cid;
	/* Pool memory for data buffers.					*/
	
	/* List maintaining the contiguous subsets of the Basic CID range that are not currently in use. */
	List*					basic_cid_avail_lptr;

	/* Stores a list of preadmitted connections from	*/
	/* a new serving BS.								*/
	List* pre_admitted_conn_lptr;
	
	/* If this BS MAC is in a multi-sector BS, this is	*/
	/* inteface to the ARP module.						*/
	Objid	mux_demux_objid;
	
	Boolean					piggy_back_bw_req_enabled;
	
	WimaxT_Ss_Be_Bw_Req_Scheduler*	be_bw_req_sched_ptr;
	
	int                     contention_based_res_timeout;
	int                     bwr_request_retries;

	/* Keep track of the UL and DL CDMA BWR service flow*/
	WimaxT_Service_Flow * dl_cdma_bwr_svc_flow_ptr;
	WimaxT_Service_Flow * ul_cdma_bwr_svc_flow_ptr;
	}; 	


/* This defines the argmem structure that is passed the */
/* first time the parent invokes the child. Information */
/* gathered on initialization of the parent process is  */
/* placed in this structure, to help the child process  */
/* initialize faster. 									*/
typedef struct WimaxT_Ptc_Init_Info
	{
	Objid						this_node_objid; 
	Objid						this_module_objid; 
	WimaxT_MAC_Address			this_mac_address; 
	WimaxT_MAC_Address			initial_bs_mac_addr; 
	int							hi_layer_instrm_ix; 
	int							hi_layer_outstrm_ix; 
	int							lo_layer_instrm_ix; 
	int							lo_layer_outstrm_ix; 
	Boolean						is_eff_on; 
	OmsT_Pr_Handle				this_process_record_handle;
	char*						this_phy_profile_name; 
	OmsT_Pr_Handle				process_rec_handle;
	WimaxT_Contention_Params* 	contend_params_ptr; 
	
	/* Begin SS-only information 					*/
	/* Transmitting the BS params via the parent-to-*/
	/* child memory is no longer needed, because the*/
	/* BS parameters are set in the data plane ptr. */
/* 	WimaxT_BS_Params*		serving_bs_params_ptr; */
	/* End SS-only information.    */
	
	/* Begin BS-only information 	*/
	/* The SS control child process */
	/* ignores this information. 	*/
	WimaxT_Phy_Profile const* global_phy_profile_ptr;  
	
	
	/* End BS-only information 		*/
	
	} WimaxT_Ptc_Init_Info; 


/****** End Parent-to-child Data Structures ********/
/***************************************************/

/*************************************************/
/********** Interrupt State Types ****************/
/*************************************************/

/* The following defines the state used in proce-*/
/* dure call interrupts for serving data packets */
/* from UGS connection queues. 					 */
typedef struct WimaxT_UGS_Service_State
	{
	Packet*		serviced_pkptr; /* Packet getting serviced    */
								/* throughout the interrupt's */
								/* pending period. Should be  */
								/* delivered when interrupt   */
								/* triggers. 				  */
	
	WimaxT_Shaper_Queue_Elem* 	sq_elem_ptr; /* UGS queue */
	
	/* Destination module objid and the instream are */
	/* information items needed for direct delivery. */
	Objid					dest_module_objid; 
	int						dest_instrm_index; 
	WimaxT_Data_Plane_Config* data_plane_info_ptr;	
	} WimaxT_UGS_Service_State; 


/* The following defines the state used in proce-*/
/* dure call interrups for serving data packets  */
/* from bandwidth request queues. 				 */
typedef struct WimaxT_BR_Service_State
	{
	Packet*		serviced_pkptr; /* Bandwidth request packet getting  */
								/* serviced throughout the interrupt */
								/* pending period. Deliver it when   */
								/* interrupt triggers. 				 */
	WimaxT_Bw_Req_Queue* 	bw_req_queue_ptr;
	
	/* We need to be aware of the scheduling   */
	/* type, because for Best Effort, we model */
	/* extra contention delay. 				   */
	WimaxT_Scheduling_Type	scheduling_type; 
	
	/* Destination module objid and the instream are */
	/* information items needed for direct delivery. */
	Objid					dest_module_objid; 
	int						dest_instrm_index; 
	
	/* Unsolicited poll period for rtPS, nrtPS */
	double 					inter_poll_time; 
	
	/* Reference to the contention probabilistic parameters. */
	WimaxT_Contention_Params* contention_params_ptr; 
	} WimaxT_BR_Service_State; 
	


/******** End Interrupt State Types **************/
/*************************************************/


/******** Argmem Passed to Control Process *******/
/* This is the argmem structure passed from the  */
/* root process of the Wimax MAC to the control  */
/* child process during invocation. There are    */
/* two contexts in which this invocation can     */
/* happen:										 */
/* 1. When the root process receives a control   */
/* 	  packet and forwards it to the control      */
/* 	  child process. 							 */
/* 2. When the root process needs the control    */
/* 	  child process to send a bandwidth request  */
/* 	  for a particular CID. 					 */
typedef struct WimaxT_Control_Argmem
	{
	/** Control packet settings **/
	Packet*  				pkptr; /* Control packet handed to control process */
	/** End control packet settings **/
	
	/** Bandwidth request settings 	**/
	WimaxT_Service_Flow*	service_flow_ptr; /* Service flow for control to make bw.req. */
	int						req_size; 		  /* Request size in bits. 					  */
	
	Boolean					is_harq_retransmit; /* If the bandwidth request is for HARQ retransmission or not. 	*/
	int						harq_channel;		/* If it is for retransmission, which channel?					*/
	
	double					map_create_time;
	/** End bandwidth request settings **/
	} WimaxT_Control_Argmem; 


/**************************************************/
/*********** OMS Data Def Structures **************/
/**************************************************/

/********* Global Service Class Definitions *******/
/* This type is used in conjuction with oms_data  */
/* global data repository. It keeps all the info  */
/* parsed from the "MAC Service Class Definitions"*/
typedef struct WimaxT_Service_Class
	{
	char*					name;  						/* Name of the service class */
	int						traffic_priority; 			/* Traffic Priority is tie-breaker */
	WimaxT_Scheduling_Type	scheduling_type; 			/* Scheduling Type: UGS, rtPS etc. */
	int						max_sustained_traffic_rate; /* QoS parameters in bits/seccond. */
	int						max_traffic_burst; 			/* QoS parameter in bytes.		   */	
	int 					min_reserved_traffic_rate;  /* QoS parameter in bits/second.   */
	double					inter_poll_time; 			/* rtPS, nrtPS: time between unso- */
														/* licited polls, in milliseconds. */
	double					max_latency; 				/* This currently is used only for */
														/* UGS for fixing the grant period.*/
	int						class_id;	
	} WimaxT_Service_Class; 

/********* Global PHY Profiles Definitions *******/
/* Acceptable types of PHY profiles */
typedef enum WimaxT_Phy_Type
	{
	WimaxC_SC = 0, 
	WimaxC_OFDMA
	} WimaxT_Phy_Type; 	

/* This type is used to hold parsed information */
/* related to frequency division in OFDMA. 		*/
typedef struct WimaxT_Frequency_Division
	{
	int		zone_extent; /* integer percentage the zone occupies within UL (or DL) */
	int		num_nulls_left;  /* guard on the low side		*/
	int		num_nulls_right; /* guard on the high side		*/ 
	int		num_data_subcarriers;  /* used to carry data 	*/
	int		num_subchannels; /* subchannels grouping data subcarriers 	*/	
	int		num_subcarriers_per_subch; /* ratio of two members above 	*/
	int		quantum_symbols; /* size of OFDMA slot in symbols 			*/
							 /* size of OFDMA slot is 1 in subchannels 	*/
	int		zone_usage_mode; /* Either FUSC or PUSC for DL or PUSC for UL.  */
	} WimaxT_Frequency_Division; 


/* This type is used in conjunction with oms_data*/
/* global data repository. It holds properties   */
/* of a PHY profile. 							 */
struct WimaxT_Phy_Profile
	{
	char*			name; 
	WimaxT_Phy_Type	type; 
	double 			frame_duration;  /* in seconds */
	double			symbol_duration; /* in seconds */
	double			ul_duration; /* in seconds, excluding RTG */
	double			dl_duration; /* in seconds, including preambles, excluding RTG */
	int				num_symbol_times_per_frame; 
	int				num_symbols_per_frame; 	

	/* Begin Frame Structure */
	int 			duration_FCH; 			/* in symbols, used only in SC	*/
	int 			duration_preambles; 	/* in symbols */
	double			duration_TTG; 			/* in seconds */
	double			duration_RTG; 			/* in seconds */
	int				dl_map_rep_count;

	/* Fast Feedback area definition                        */
	int fast_feedback_symbols;
	int fast_feedback_subch;
	int fast_feedback_slots;
	
	/* The contention areas occur in the UL subframe.		*/ 
	/* In OFDMA, these contention areas are rectangular, 	*/
	/* aligned to the left edge of the UL subframe. Thus, 	*/
	/* each area is specified by two dimensions: # symbol 	*/
	/* times, # of subchannels. The first area (initial and */
	/* handover ranging) starts at the top left corner of 	*/
	/* the UL subframe. Each subsequent area follows below 	*/
	/* the previous one, on the frequency axis. 			*/
	/* Number of symbol times used for contention. Used for */
	/* both Single Carrier (SC) and OFDMA. The name of the  */
	/* data member reflects OFDMA use cases, out of which   */
	/* SC use case is just a subset. 						*/
	int				contention_irng_ho_symbols;  /* for OFDMA: I.Rng,HO; for SC: I.Rng. */
	int				contention_prng_bwr_symbols; /* for OFDMA: P.Rng./Bw.Req; for SC: Bw.Req. */

	/* Number of subchannels used for contention. */
	/* Used for OFDMA only. 					  */
	int				contention_irng_ho_subch;    
	int				contention_prng_bwr_subch; 

	/* Based on the dimensions in (symbol times, subchannels)	*/
	/* defined for each contention area, we can count how many  */
	/* transmission opportunities (slots) can be accomodated    */
	/* within the contention area in each frame. The number of  */
	/* slots per frame is useful in counting backoff. Deriving  */
	/* the number of slots per frame in each category is based  */
	/* on the constant size of a slot in units of:              */
	/* subchannel x symbol time for OFDMA (for SC, symbol time).*/
	int				contention_irng_ho_slots; 
	int				contention_prng_bwr_slots; 
	
	/* This is used only in Single Carrier, because   	*/
	/* the allocation quantum is defined on each zone 	*/
	/* arising from frequency division, in OFDMA. 		*/
	int				allocation_quantum; /* allocation quantum, in symbols */
										/* allocation quantum, in subchannels is always 1 */
	
	Boolean			is_uldl_boundary_variable; 
	int				num_symbol_times_per_ul; /* relevant only for fixed ul/dl */
	int				num_symbol_times_per_dl; /* relevant only for fixed ul/dl */
	/* End Frame Structure */
	
	WimaxT_Duplexing_Technique 	duplex_mode; 
	double			tc_overhead_factor; /* proportion of FEC block */
	
	/* Begin Frequency Band */
	double			base_frequency; /* GHz */
	double 			bandwidth; 		/* MHz */
	int				num_subcarriers; 
	int				fft_index;
	/* End Frequency Band */
	
	/* OFDMA-specific parameters, related */
	/* to frequency division. 			  */
	/* These pointers stay NIL for SC. 	  */
	WimaxT_Frequency_Division*		dl_freq_division_ptr; 
	WimaxT_Frequency_Division*		ul_freq_division_ptr; 
	}; 

/* MS context shared via ASN.			*/
typedef struct WimaxT_Conn_Shared_Context_Info
	{
	WimaxT_Service_Flow* 			service_flow_ptr;	
	WimaxT_Shaper_Queue_Elem*		conn_tx_context_ptr;
	WimaxT_Receiver_Conn_Element*	conn_rx_context_ptr;
	} WimaxT_Conn_Shared_Context_Info;


/*********** Global Contention Parameters **********/
/* This type is used in conjuction with oms_data   */
/* global data repository. It holds settings for   */
/* contention delay modeling. In Version1, there   */
/* is no explicit modeling of contention. Instead, */
/* a delay sampled from a distribution defines the */
/* time lost by a bandwidth requests in trying to  */
/* access the contention part of the frame. 	   */
struct WimaxT_Contention_Params
	{
	char*				retries_distrib_name;   /* The average number of retries */
												/* until contention access       */
												/* succeeds. 					   */
	OmsT_Dist_Handle	delay_dist_hdl;
	};

/*********** OMS Data Def Structures **************/
/**************************************************/



/********* Extern Variables ********/
extern Cmohandle	wimax_catmem_handle;

/********* Prototype Definitions ********/
/* Prototypes for all functions defined */
/* in the wimax_support external file.  */
Prohandle				wimax_support_prohandle_from_mac_find (WimaxT_MAC_Address mac_address); 
Objid					wimax_support_module_objid_from_mac_find (WimaxT_MAC_Address mac_address); 
WimaxT_MAC_Address		wimax_support_mac_addr_from_module_objid_find (Objid mac_module_objid);
	
WimaxT_Multiplexer*		wimax_support_multiplexer_create (double  be_bw_request_delay, const WimaxT_Phy_Profile* profile_ptr); 
/* Flush one from multiplexer */
void					wimax_support_from_mux_one_cid_flush (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr, WimaxT_Service_Flow* service_flow_ptr); 
void					wimax_support_from_mux_hash_one_cid_flush_by_cid (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr, WimaxT_CID cid);

/* Flush all connections from multiplexer */
void					wimax_support_mux_flush (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr); 
/* Selectively flush connections from multiplexer */
void					wimax_support_mux_by_bcid_flush (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr, WimaxT_CID bcid); 

void					wimax_support_mux_list_remove (WimaxT_Multiplexer* mux_ptr, WimaxT_Service_Flow* svc_flow_ptr);
void 					wimax_support_demux_list_remove (WimaxT_Demultiplexer* demux_ptr, WimaxT_Service_Flow* svc_flow_ptr);

void					wimax_support_one_svc_flow_stats_setup (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* config_ptr, Objid ss_mac_objid); 

void					wimax_support_service_flow_activate (WimaxT_Service_Flow* service_flow_ptr, Boolean is_bs_context, 
								WimaxT_Multiplexer* mux_ptr, WimaxT_Demultiplexer* demux_ptr, 
								PrgT_Bin_Hash_Table* active_classifier_htable_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr, const WimaxT_Phy_Profile * phy_profile_ptr); 
void 					wimax_support_to_demux_conn_add (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr); 
void 					wimax_support_to_demux_conn_update (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);

void					wimax_support_to_mux_conn_add (WimaxT_Service_Flow* service_flow_ptr, 
	                            WimaxT_Data_Plane_Config* data_plane_info_ptr, const WimaxT_Phy_Profile * phy_profile_ptr); 
void					wimax_support_to_mux_conn_update (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);

WimaxT_Shaper_Queue_Elem*	wimax_support_shaper_queue_elem_create (WimaxT_Service_Flow* service_flow_ptr, 
								WimaxT_Multiplexer* mux_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr,
	                            const WimaxT_Phy_Profile * phy_profile_ptr);

void					wimax_support_shaper_queue_elem_destroy (WimaxT_Shaper_Queue_Elem* sq_elem_ptr); 
void					wimax_support_conn_classifier_add (WimaxT_Service_Flow* service_flow_ptr, 
								PrgT_Bin_Hash_Table* active_classifier_htable_ptr); 
void					wimax_support_conn_classifier_update (WimaxT_Service_Flow* service_flow_ptr, 
								PrgT_Bin_Hash_Table* active_classifier_htable_ptr, WimaxT_MAC_Address old_dest_addr);

void					wimax_support_pk_send (Packet* pkptr, Objid dest_module_objid, int instrm_index, double transmission_delay); 
void*					wimax_support_service_flow_copy_proc (void* data_ptr, size_t size); 
void					wimax_support_service_flow_dealloc_proc (void* PRG_ARG_UNUSED(data_ptr)); 
void*					wimax_support_map_copy_proc (void* data_ptr, size_t size); 
void					wimax_support_map_dealloc_proc (void* PRG_ARG_UNUSED(data_ptr)); 
void*					wimax_support_pkt_ptr_field_do_not_mem_copy_proc (void* data_ptr, size_t PRG_ARG_UNUSED (size));
void					wimax_support_pkt_ptr_field_do_not_dealloc_proc (void* PRG_ARG_UNUSED(data_ptr));
void*					wimax_support_target_list_copy_proc (void* bs_list, size_t PRG_ARG_UNUSED (size));
void 					wimax_support_target_list_dealloc_proc (void* bs_list);

WimaxT_MAC_Service_Intrpt_Info*		wimax_support_mac_service_interrupt_info_create (void); 
void								wimax_support_mac_service_interrupt_info_dealloc (WimaxT_MAC_Service_Intrpt_Info* info_ptr); 
WimaxT_Classifier_Set*				wimax_support_classifier_set_create (void); 
WimaxT_Classifier_Info*				wimax_support_classifier_info_create (Objid ith_row_objid);
WimaxT_Classifier_Info*				wimax_support_default_classifier_info_create (void); 
Boolean 							wimax_support_is_packet_delivery_pending (WimaxT_Data_Plane_Config* data_plane_ptr);
void								wimax_support_by_mac_overhead_rate_augment (int* rate_bps_ptr, int avg_sdu_size, int mac_header_size);
double								wimax_support_by_phy_overhead_rate_augment (int rate_bps, double coding_rate, int modulation, double fec_overhead_factor);
Packet*								wimax_support_bw_request_pk_generate (WimaxT_Service_Flow* service_flow_ptr, double req_size); 
void								wimax_support_service_flow_print_debug (WimaxT_Service_Flow*  service_flow_ptr);
int									wimax_support_random_retry_delay (WimaxT_Contention_Params* contention_params_ptr);
OmsT_Buffer_Insert 					wimax_support_fifo_insert (OmsT_Buffer_Handle PRG_ARG_UNUSED(buffer), void* insert_pkptr_v,	void* existing_pkptr_v, double PRG_ARG_UNUSED(existing_time), void* PRG_ARG_UNUSED(insert_data_ptr));

WimaxT_Receiver_Conn_Element*		wimax_support_receiver_conn_elem_create (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);
void								wimax_support_receiver_conn_elem_destroy (WimaxT_Receiver_Conn_Element* rx_conn_elem_ptr); 
WimaxT_Demultiplexer*				wimax_support_demultiplexer_create (void);
/* Flush one from demultiplexer */
void 								wimax_support_from_demux_one_cid_flush (WimaxT_Demultiplexer* demux_ptr, WimaxT_Service_Flow* service_flow_ptr); 
void 								wimax_support_from_demux_hash_one_cid_flush_by_cid (WimaxT_Demultiplexer* demux_ptr, WimaxT_CID cid);

/* Flush all connections from demultiplexer */
void 								wimax_support_demux_flush (WimaxT_Demultiplexer* demux_ptr);
/* Selectively flush connections from demultiplexer */
void								wimax_support_demux_by_bcid_flush (WimaxT_Demultiplexer* demux_ptr, WimaxT_CID bcid); 

WimaxT_Ranging_State*				wimax_support_ranging_state_create (WimaxT_BS_Params* serving_bs_params_ptr, Objid ss_mac_objid);

OmsT_Buffer_Pool_Handle	
wimax_bs_sched_buffer_request_pool_create (
	double	bwr_size_vptr,  
	double	max_req_vptr, 
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_vptr,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_vptr,
	OmsT_Buffer_Create * status_ptr);

OMSC_EXPORT OmsT_Buffer_Pool_Handle	
wimax_bs_sched_buffer_request_subpool_create (
	OmsT_Buffer_Pool_Handle parent_pool_ptr,
	double	bwr_size_vptr,  	/* Maximum number or OmsC_Buffer_Infinite */
	double	max_req_vptr, 		/* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_vptr,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_vptr,
	OmsT_Buffer_Create * status_ptr);

void							wimax_support_error (const char* msg1, const char* msg2, const char* msg3);
WimaxT_Seg_Buffer* 				wimax_support_segmentation_buffer_create (void);
void							wimax_support_segmentation_buffer_destroy (WimaxT_Seg_Buffer* buffer_ptr); 
void 							wimax_support_conn_queue_destroy (WimaxT_Conn_Queue*  conn_queue_ptr); 
int								wimax_support_bw_req_next_req_size_remove (WimaxT_Bw_Req_Queue* bwr_q_ptr)	;
Packet*							wimax_support_bw_req_next_req_remove (WimaxT_Bw_Req_Queue* bwr_q_ptr);
int							wimax_support_bw_req_next_be_req_remove (WimaxT_Bw_Req_Queue* bwr_q_ptr, int cid);

void							wimax_support_bw_req_queue_destroy (WimaxT_Bw_Req_Queue* bwr_q_ptr); 
void							wimax_support_bw_req_queue_flush (WimaxT_Bw_Req_Queue* bwr_q_ptr);
void			 				wimax_support_segmentation_buffer_flush (WimaxT_Seg_Buffer*	seg_buf_ptr);

void							wimax_support_flow_frag_pack_info_print (WimaxT_Service_Flow* service_flow_ptr);
Sbhandle 						wimax_support_reassembly_buffer_create (void);
Packet* 						wimax_support_segmentation_buffer_fragment_dequeue (WimaxT_Seg_Buffer* seg_buf_ptr, int size_bits);

void						wimax_support_mac_to_control_bw_req_indicate (WimaxT_Service_Flow* service_flow_ptr, int size, Boolean is_harq_retransmit, int harq_channel, WimaxT_Data_Plane_Config* data_plane_info_ptr);
void						wimax_support_bw_request_insert (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, int bwr_size_bits);

/* Prototypes for ARQ functions (wimax_arq_support.ex.c).	*/
int							wimax_arq_higher_layer_sdu_bwr_size_compute (WimaxT_Shaper_Queue_Elem* sq_elem_ptr);
void						wimax_arq_tx_module_info_print (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
void						wimax_arq_rx_module_info_print (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr);
void						wimax_arq_sync_loss_timer_schedule (WimaxT_Arq_Tx_Module_Data* arq_tx_ptr);
Boolean						wimax_arq_rx_bsn_processing (Packet* mac_pdu_pkptr, WimaxT_Receiver_Conn_Element* rx_conn_elem_ptr);
Packet*						wimax_arq_grant_processing (int grant_size_bits, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_arq_feedback_processing (Packet* ack_pkptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);
void						wimax_arq_discard_msg_processing (Packet* arq_discard_pkptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);
void						wimax_arq_reset_msg_processing (Packet* reset_pkptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);
WimaxT_Arq_Rx_Module_Data* 	wimax_arq_rx_module_create (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);
void						wimax_arq_rx_module_destroy (WimaxT_Arq_Rx_Module_Data* arq_module_ptr);
WimaxT_Arq_Tx_Module_Data*	wimax_arq_tx_module_create (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr);
void						wimax_arq_tx_module_destroy (WimaxT_Arq_Tx_Module_Data* arq_module_ptr); 
void						wimax_arq_system_init (void);
void						wimax_arq_sdu_number_init (WimaxT_Arq_Sdu_Number* next_sdu_ptr);

void					wimax_arq_rx_in_sequence_sdu_process (WimaxT_Arq_Rx_Module_Data* arq_rx_ptr, Packet* sdu_pkptr, int output_stream);
void					wimax_arq_sdu_number_init (WimaxT_Arq_Sdu_Number* next_sdu_ptr);
int						wimax_arq_block_size_bits_from_service_flow_get (WimaxT_Service_Flow* service_flow_ptr);

WimaxT_Seg_Buffer*			wimax_support_segmentation_buffer_create (void);
Sbhandle 					wimax_support_reassembly_buffer_create (void);

WimaxT_Request_Element*	wimax_support_request_element_create (int bw_req_size_bits, int bw_req_size_symbols, WimaxT_Request_Purpose purpose, WimaxT_Region region, WimaxT_Service_Flow * service_flow_ptr); 
void					wimax_support_request_element_destroy (WimaxT_Request_Element** bwr_pptr);

void					wimax_support_req_grant_svc_print_proc (const void* state_ptr, PrgT_List* dump_lptr);
void					wimax_support_ie_grant_svc_print_proc (const void* state_ptr, PrgT_List* dump_lptr);
void					wimax_support_objid_print_proc (const void* state_ptr, PrgT_List* dump_lptr); 
double					wimax_support_delivery_time_extract (WimaxT_IE* ie_elem_ptr, const WimaxT_Phy_Profile* phy_ptr); 
void					wimax_support_grant_to_data_plane_give (void* grant_ptr);

void					wimax_mac_support_dequeue_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr);
void					wimax_mac_support_queue_size_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr);

void					wimax_support_mux_connections_print (WimaxT_Multiplexer*		mux_ptr);
void					wimax_support_demux_connections_print (WimaxT_Demultiplexer*  demux_ptr); 
void				wimax_support_admitted_flows_print (List* service_flow_lptr);


void*					wimax_support_map_hash_element_insert (WimaxT_Map* map_ptr, void* elem_vptr, int cid, int purpose);
void*					wimax_support_map_hash_element_get (const WimaxT_Map* map_ptr, int cid, int purpose);

WimaxT_Service_Flow*	wimax_support_bcid_flow_generate (WimaxT_CID basic_cid, WimaxT_Data_Plane_Config* data_plane_ptr, 
	Objid dest_mac_objid, WimaxT_MAC_Address dest_mac_address, 
	Objid src_mac_objid, WimaxT_MAC_Address src_mac_address, 
	int src_instrm_index, int dest_instrm_index, 
	char* src_nodename_ptr, char* dest_nodename_ptr); 

void
wimax_support_bcid_flow_update (WimaxT_Service_Flow* service_flow_ptr, WimaxT_CID basic_cid, WimaxT_Data_Plane_Config* data_plane_ptr, 
	Objid dest_mac_objid, WimaxT_MAC_Address dest_mac_address, 
	Objid src_mac_objid, WimaxT_MAC_Address src_mac_address, 
	int src_instrm_index, int dest_instrm_index, 
	char* src_nodename_ptr, char* dest_nodename_ptr);

WimaxT_Service_Flow*	wimax_support_broadcast_flow_generate (WimaxT_SFID sfid, WimaxT_Data_Plane_Config* data_plane_ptr, int instrm_index, Objid ss_mac_objid, Objid bs_mac_objid);

WimaxT_Admission_Element*	wimax_support_adm_ctrl_element_hash_access (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Service_Flow* svc_flow_ptr);
WimaxT_Admission_Element*	wimax_support_adm_ctrl_element_hash_remove (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Service_Flow* svc_flow_ptr);
void 						wimax_support_adm_ctrl_elements_remove_per_ss (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_CID basic_cid);

WimaxT_Mac_Header_Fields*	wimax_support_mac_header_fields_create (int header_type, int cid);
void						wimax_support_grant_mgmt_suheader_piggyback_bwr_set (Packet* mac_pdu_pkptr, int bwr_size);
int 						wimax_support_grant_mgmt_suheader_piggyback_bwr_get (Packet* mac_pdu_pkptr);
Packet*						wimax_support_generic_mac_pdu_create (int cid);	
void						wimax_support_adm_ctrl_element_hash_key_create (WimaxT_Service_Flow* svc_flow_ptr, char* hash_key_str);
WimaxT_UGS_Request_Injector* wimax_support_ertps_bw_req_process (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Service_Flow* service_flow_ptr, double allocation_per_frame_bits, int harq_channel, const WimaxT_Phy_Profile* phy_prof_ptr);
void						wimax_support_ertps_allocation_change_process (WimaxT_UGS_Request_Injector* ertps_injector_ptr, double allocation_per_frame_size, int harq_channel);

void						wimax_support_ertps_state_init (WimaxT_Ertps_State* ertps_state_ptr);

int							wimax_support_piggyback_bwr_evaluate (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem*  sq_elem_ptr, const WimaxT_Phy_Profile* phy_prof_ptr, int grant_size_bits, int grant_size_symbols);
int 						wimax_support_grant_mgmt_subheader_bwr_size_get (Packet* mac_pdu_pkptr);
int							wimax_support_cdma_alloc_ie_salt_generate (WimaxT_Request_Purpose purpose, int cdma_code, int symb_index, int subch_index, int frame_number); 	
WimaxT_Notification_State*	wimax_support_notification_state_create (void* 	client_notify_ptr, double threshold, Objid client_mod_objid, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction);
WimaxT_Notification_State* wimax_support_notification_state_get (WimaxT_Measurement_Entity * m_entity_ptr, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction);
WimaxT_Measurement_State*	wimax_support_measurement_state_create (double alpha);
WimaxT_Measurement_Entity*	wimax_support_measurement_entity_create (WimaxT_Notification_State* notify_state_ptr, WimaxT_Measurement_State* measure_state_ptr);

WimaxT_Measurement_Entity*	wimax_support_measurement_element_create_insert (PrgT_Bin_Hash_Table* hash_ptr, double alpha, int key);

void						wimax_support_measurement_write (WimaxT_Measurement_Entity* m_entity_ptr, double value, double alpha); 
Boolean						wimax_support_measurement_read (WimaxT_Measurement_Entity* m_entity_ptr, double* value_ptr);  
Boolean						wimax_support_measurement_read_db (WimaxT_Measurement_Entity* m_entity_ptr, double* value_ptr);

void						wimax_support_measurement_reset (WimaxT_Measurement_Entity* m_entity_ptr); 
void						wimax_support_measurement_notify_threshold_set (WimaxT_Measurement_Entity* m_entity_ptr, double value, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction);
void						wimax_support_measurement_notification_disable (WimaxT_Measurement_Entity* m_entity_ptr); 
void						wimax_support_service_flow_to_new_bs_adjust (WimaxT_Service_Flow* service_flow_ptr, WimaxT_BS_Params* bs_params_ptr); 
void						wimax_support_ranging_state_reset (WimaxT_Ranging_State* rng_state_ptr); 


/**  Mobility Functions.			**/
void						wimax_mob_bs_system_init (Objid bs_objid, WimaxT_BS_ID* bs_id_ptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);
Compcode					wimax_mob_bs_nbr_discover (Objid mod_objid, Objid bs_node_objid, WimaxT_Data_Plane_Config* data_plane_config_ptr, char* phy_profile_name_str);
void						wimax_mob_nbr_adv_nbr_list_print (WimaxT_Data_Plane_Config* data_plane_config_ptr);
Packet*						wimax_mob_nbr_adv_interval_check (WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_mob_nbr_adv_process (Packet* mob_nbr_adv_pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);
void 						wimax_mob_nbr_ho_failed_attempt_count (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_BS_ID bs_id);

void						wimax_mob_ms_system_init (Objid module_objid, WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_mob_scan_nbr_list_print (WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_mob_scan_nbr_adv_list_reset (WimaxT_Data_Plane_Config* data_plane_config_ptr);

int							wimax_mob_ms_scan_mode_next_frame_schedule (WimaxT_Data_Plane_Config* data_plane_config_ptr);
void 						wimax_mob_scan_interval_request_send (WimaxT_Data_Plane_Config* data_plane_config_ptr, int cid, double measurement);
void						wimax_mob_scan_request_msg_process (Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr, const WimaxT_Phy_Profile* phy_prof_ptr);
void						wimax_mob_scan_response_msg_process (Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr, const WimaxT_Phy_Profile* phy_prof_ptr);
int							wimax_mob_ms_scan_mode_next_frame_schedule (WimaxT_Data_Plane_Config* data_plane_config_ptr);
Boolean 					wimax_mob_scan_nbr_bs_measurement_update (WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_mob_scan_target_bs (WimaxT_Data_Plane_Config* data_plane_ptr);	
Boolean						wimax_mob_refresh_candidate(WimaxT_Data_Plane_Config* data_plane_ptr);	
WimaxT_BS_ID				wimax_mob_scan_next_nbr_bs_id_to_scan_get (WimaxT_Data_Plane_Config* data_plane_config_ptr);
int 						wimax_mob_scan_serving_bs_id_get (WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_mob_bs_scan_monitoring_list_remove (WimaxT_Bs_Scan_Module_Info* bs_scan_info_ptr, WimaxT_Ms_Scan_Mode_State* ms_scan_state_ptr);
void						wimax_mob_bs_scan_ho_state_timers_cancel (WimaxT_Associated_SS_Info* ms_info_ptr);

void 						wimax_mob_control_msg_send (Packet* msg_pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr, int cid);
		
void						wimax_mob_bs_scanning_mode_evaluate_all_ss (WimaxT_Data_Plane_Config* data_plane_config_ptr);


int							wimax_mob_scan_mode_interval_evaluate (WimaxT_Ms_Scan_Mode_State* ms_scan_mode_state_ptr);
void						wimax_mob_scan_measurement_module_registration (WimaxT_Data_Plane_Config* data_plane_config_ptr, Objid mod_objid);
void						wimax_mob_bs_scan_measurement_module_registration (WimaxT_Data_Plane_Config* data_plane_config_ptr, Objid mod_objid, int basic_cid, int measurement_type);

void						wimax_mob_bs_mobility_ms_state_create_init (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Associated_SS_Info* ms_info_ptr);
void						wimax_mob_msho_request_msg_process (Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr, const WimaxT_Phy_Profile* phy_prof_ptr);
Boolean						wimax_mob_bsho_response_msg_process (Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_mob_ho_ind_msg_process (Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);
void 						wimax_mob_scan_ms_ho_request_send (WimaxT_Data_Plane_Config* data_plane_config_ptr, const WimaxT_Phy_Profile* phy_prof_ptr);
void						wimax_mob_ho_ind_msg_send (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_BS_ID target_bs, int ho_ind_type)	;

int 						wimax_support_packet_role_get (Packet* pkptr);
WimaxT_Associated_SS_Info*	wimax_support_ss_info_get_from_cid (WimaxT_Data_Plane_Config* data_plane_info_ptr, int cid);
WimaxT_Associated_SS_Info*	wimax_support_ss_info_get_from_svf (WimaxT_Data_Plane_Config* data_plane_info_ptr, WimaxT_Service_Flow* service_flow_ptr);
void						wimax_support_ss_info_destroy (WimaxT_Associated_SS_Info**	ms_info_pptr);
void 						wimax_mob_ho_target_bs_measurement_update (WimaxT_Data_Plane_Config* data_plane_config_ptr, const WimaxT_Phy_Profile* phy_prof_ptr, Boolean* proceed_with_ho_flag_ptr);
void 						wimax_mob_scan_response_start (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Ms_Scan_Mode_State*	ms_scan_state_ptr, const WimaxT_Phy_Profile* phy_prof_ptr);
void						wimax_mob_bs_ho_cancel_after_rng (WimaxT_Data_Plane_Config* data_plane_ptr, const WimaxT_Phy_Profile* phy_prof_ptr);
void						wimax_mob_bs_ho_flush_old_basic_cid (WimaxT_Data_Plane_Config* data_plane_ptr);
void						wimax_mob_ms_scan_module_reset  (WimaxT_Data_Plane_Config* data_plane_config_ptr);
void 						wimax_mob_ho_delay_stat_write (WimaxT_Data_Plane_Config* data_plane_config_ptr);

void						wimax_support_mac_connection_pk_enqueue (Packet* sdu_pkptr, WimaxT_CID cid, WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Contention_Params* contention_ptr);
void						wimax_support_mac_traffic_dropped_stat_only_node_update (Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);
void						wimax_support_mac_data_traffic_sent_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr, double time, WimaxT_Data_Plane_Config* data_plane_config_ptr);	
WimaxT_Polling_Service_Queue* 	wimax_bs_control_sched_poll_serv_q_access_by_index (WimaxT_Bs_Scheduler_Handle* sched_ptr, int q_index);
WimaxT_Best_Effort_Queue* 		wimax_bs_control_sched_be_serv_q_access_by_index (WimaxT_Bs_Scheduler_Handle* sched_ptr, int q_index);
void							wimax_bs_control_sched_polling_service_q_destroy (WimaxT_Polling_Service_Queue** new_ps_q_pptr);
void							wimax_bs_control_sched_be_service_q_destroy (WimaxT_Best_Effort_Queue** new_be_q_pptr);
void						wimax_support_bs_control_basic_cid_list_add (WimaxT_CID bcid, List* basic_cid_avail_lptr);
void						wimax_support_access_service_net_ip_addr_str_process (char* asn_ip_addr_str, WimaxT_BS_Params* bs_params_ptr);



WimaxT_Ms_Shared_Context_Info* 		wimax_mob_asn_ms_shared_context_create (WimaxT_MAC_Address mac_addr, Objid mac_objid);
void 								wimax_mob_asn_ms_shared_context_destroy (WimaxT_Ms_Shared_Context_Info** ms_cntxt_pptr);
WimaxT_Conn_Shared_Context_Info*	wimax_mob_asn_shared_context_entry_get (WimaxT_Ms_Shared_Context_Info* ms_cntxt_ptr, int index);
int									wimax_mob_asn_shared_context_entry_count_get (WimaxT_Ms_Shared_Context_Info* ms_cntxt_ptr);
WimaxT_Conn_Shared_Context_Info*	wimax_mob_asn_ms_shared_context_find (WimaxT_Ms_Shared_Context_Info* ms_cntxt_ptr,WimaxT_Service_Flow* service_flow_ptr);
void								wimax_mob_asn_ms_shared_context_update (WimaxT_Ms_Shared_Context_Info* ms_cntxt_ptr,WimaxT_Service_Flow* service_flow_ptr, WimaxT_Shaper_Queue_Elem* conn_tx_context_ptr, WimaxT_Receiver_Conn_Element*	conn_rx_context_ptr);
void								wimax_mob_asn_ms_shared_context_flow_add (WimaxT_Ms_Shared_Context_Info* ms_cntxt_ptr,WimaxT_Service_Flow* service_flow_ptr);
WimaxT_Ms_Shared_Context_Info*		wimax_mob_asn_ms_shared_context_duplicate (WimaxT_Ms_Shared_Context_Info* src_ms_cntxt_ptr);
WimaxT_Conn_Shared_Context_Info*	wimax_mob_asn_conn_context_create (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Shaper_Queue_Elem*	conn_tx_context_ptr, WimaxT_Receiver_Conn_Element*	conn_rx_context_ptr);
void								wimax_mob_asn_conn_context_update (WimaxT_Conn_Shared_Context_Info* conn_cntxt_ptr, WimaxT_Service_Flow* service_flow_ptr, WimaxT_Shaper_Queue_Elem*	conn_tx_context_ptr, WimaxT_Receiver_Conn_Element*	conn_rx_context_ptr);
void								wimax_mob_asn_conn_context_destroy (WimaxT_Conn_Shared_Context_Info** conn_cntx_pptr);

void 								wimax_mob_asn_bsho_ms_shared_context_insert (WimaxT_Data_Plane_Config* data_plane_ptr, WimaxT_Ms_Shared_Context_Info* ms_shared_context_ptr, double lifetime_sec);
void 								wimax_mob_asn_ho_ms_context_duplicate_store (WimaxT_Data_Plane_Config* data_plane_ptr, WimaxT_Ms_Shared_Context_Info *src_ms_contxt_ptr);


void 								wimax_mob_asn_ms_shared_context_destroy_call (void* data_plane_config_vptr, int code);
WimaxT_Ms_Shared_Context_Info* 		wimax_mob_ms_shared_context_remove (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_MAC_Address mac_addr);
WimaxT_Ms_Shared_Context_Info* 		wimax_mob_ms_shared_context_access (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_MAC_Address mac_addr);
Packet*								wimax_mob_asn_ms_shared_context_pk_info_add (WimaxT_Data_Plane_Config* data_plane_info_ptr, WimaxT_Ms_Shared_Context_Info* ms_cntxt_ptr);
Boolean								wimax_mob_asn_ms_shared_context_available_capacity_check (WimaxT_Ms_Shared_Context_Info* src_ms_cntxt_ptr, WimaxT_Admission_State_Info adm_ctrl_state);
void								wimax_mob_asn_msg_process (WimaxT_Data_Plane_Config* data_plane_info_ptr, WimaxT_Admission_State_Info adm_ctrl_state, Packet* asn_msg_pkptr);

int									wimax_support_burst_profile_order (const void * a_ptr, const void * b_ptr);
void								wimax_support_extra_info_cleanup (List* components_lptr, WimaxT_IE_Dim_Type ie_type);
void								wimax_support_ie_cleanup (WimaxT_IE* ie_ptr);
void								wimax_support_flow_information_bits_stat_update (WimaxT_Service_Flow * svc_flow_ptr, Boolean is_disconnected);
void								wimax_support_flows_information_bits_stat_update (WimaxT_Associated_SS_Info * ss_info_ptr, WimaxT_Region region, Boolean is_disconnected);

void								wimax_support_bw_req_grant_conceded_update(WimaxT_Shaper_Queue_Elem* sq_elem_ptr, int used_grant_size_bytes);
Packet*								wimax_support_bw_req_request_requirements_by_cid_pk_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_CID cid, WimaxT_Bw_Req_Type req_type);
int									wimax_support_bw_req_conn_total_requirements_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_CID cid);
Boolean								wimax_support_be_bw_requirements_not_empty (WimaxT_Data_Plane_Config* data_plane_config_ptr);
WimaxT_Ss_Be_Bw_Req_Scheduler*		wimax_support_be_bw_request_sched_create (void);
int									wimax_support_bw_req_request_requirements_by_cid_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_CID cid, WimaxT_Bw_Req_Type req_type);
WimaxT_CID							wimax_support_be_bw_req_next_cid (WimaxT_Data_Plane_Config* data_plane_config_ptr);

int									wimax_support_bs_bw_req_requirements_bytes_get (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id);
int									wimax_support_bs_bw_req_requirements_bytes_increase (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id, int increase_value);
int									wimax_support_bs_bw_req_requirements_bytes_decrease (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id, int decrease_value);
int									wimax_support_bs_bw_req_requirements_bytes_reset (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id, int increase_value);
double								wimax_support_compute_mac_and_phy_overhead (WimaxT_Service_Flow* svc_flow_ptr, int rate_bps, const WimaxT_Phy_Profile* phy_prof_ptr);

WimaxT_Harq_Retransmit_Phy_Info*	wimax_harq_phy_info_process (WimaxT_Service_Flow* service_flow_ptr, int harq_channel);


WimaxT_Bw_Req_Queue_Elem *
wimax_support_bw_req_queue_elem_create (WimaxT_CID cid, double bw_req_size, int bwr_backoff_start, int bwr_backoff_end, int contention_based_res_timeout);

void 
wimax_support_bw_req_queue_elem_destroy (WimaxT_Bw_Req_Queue_Elem * bw_req_elem_ptr);

Boolean
wimax_support_cdma_bwr_ready_for_tx (WimaxT_Bw_Req_Queue_Elem * bw_req_queue_elem_ptr);

void
wimax_support_cdma_bwr_list_elem_destroy (List * bwr_lptr);

void 
wimax_support_bw_req_queue_elem_destroy_void (void * void_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
