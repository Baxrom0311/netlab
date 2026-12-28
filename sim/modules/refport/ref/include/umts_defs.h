/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/umts_defs.h (59966 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* Definitions for UMTS protocol model. */

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.	*/
#ifndef		_UMTS_H_INCLUDED_
#define		_UMTS_H_INCLUDED_

#include	<stdlib.h>
#include	<math.h>
#include	<oms_dist_support.h>
#include	<oms_buffer.h>
#include	<prg_mapping.h>
#include	"ip_addr_v4.h"

#include	"umts_logical_ch_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

/** General Constants						**/
#define C							3.0E+08		/* speed of light (m/s) */

#define SIXTEEN_PI_SQ				(16.0 * VOSC_NA_PI * VOSC_NA_PI)	
#define BOLTZMANN					1.379E-23
#define BKG_TEMP					290.0
#define AMB_NOISE_LEVEL				1.0E-26

/** UMTS Constants.							**/

#define UMTSC_WCDMA_BANDWIDTH		3840000		/* Hz */
#define UMTSC_WCDMA_CHIP_RATE		3840000		/* cps */

#define UMTSC_PRE_RACH_DATA_RATE	15000.0		/* bps */
#define UMTSC_PAG_DATA_RATE			15000.0		/* bps */
#define UMTSC_DSCH_DATA_RATE		64000.0		/* bps */
#define UMTSC_CPCH_DATA_RATE		64000.0		/* bps */
#define UMTSC_SIGN_DATA_RATE		2500.0		/* bps */
#define UMTSC_UL_MIN_FREQ			1920.0		/* MHz */
#define UMTSC_UL_CENT_FREQ			1921.920	/* MHz */
#define UMTSC_UL_WAVELENGTH			0.156094	/* meters */
#define UMTSC_UL_WAVELENGTH_SQ		0.0243653	/* m^2 */
#define UMTSC_DL_MIN_FREQ			2110.0		/* MHz */
#define	UMTSC_DL_CENT_FREQ			2111.920 	/* MHz */
#define UMTSC_DL_WAVELENGTH			0.142051 	/* meters */
#define UMTSC_DL_WAVELENGTH_SQ		0.0201785	/* m^2 */

#define	UMTSC_FRAME_LENGTH			0.010		/* seconds */
#define UMTSC_TTI_MAX               0.080       /* seconds */
#define UMTSC_ACCESS_SLOT_LENGTH	(2 * UMTSC_FRAME_LENGTH) / 15.0; /* seconds*/
#define	UMTSC_CPICH_MEASURE_PERIOD	0.200		/* seconds */

#define UMTSC_UE_NOISE_FIGURE       5           /* dB */
#define UMTSC_UTRAN_NOISE_FIGURE    5           /* dB */
#define UMTSC_UE_MAX_TX_POWER       0.5			/* Watts */ /* for total of all channels */
#define UMTSC_NODE_B_MAX_TX_POWER   20.0        /* Watts */ /* for total of all channels */

#define	UMTSC_FACH_TAGAIN			11.43		/* dB */ /* Used in FACH Tx Power comp.  */		

#define UMTSC_TTI_PRE_RACH			20/15		/* ms */
#define UMTSC_TTI_CPCH				10			/* ms */

#define	UMTSC_MAX_ACTIVE_SET_SIZE	7

#define UMTSC_SIGN_BLER				0.000001
#define	UMTSC_DSCH_BLER				0.01
#define UMTSC_CPCH_BLER				0.01

#define  UMTSC_SIMEFF_NONE			0
#define  UMTSC_SIMEFF_CONST_BLER	1

/* Approximate time it takes for IP routing	*/
/* tables to be set up.						*/
#define UMTSC_IP_SETUP_TIME			91.0		/* s */

#define	QoS0						0
#define	UMTSC_QOS_0					0
#define	QoS1						1
#define	UMTSC_QOS_1					1
#define QoS2						2
#define UMTSC_QOS_2					2
#define QoS3						3
#define UMTSC_QOS_3					3

/* Define special QoS value for signaling 	*/
/* channels.								*/
#define UMTSC_QOS_SIGNALING			-1
#define UMTSC_QOS_SIG_INDEX			4
#define QoSS						4

/* QoS settings for Signaling Channels.		*/
#define UMTSC_SIG_QOS_MAX_BITRATE_UPLINK			UMTSC_SIGN_DATA_RATE/1000
#define UMTSC_SIG_QOS_MAX_BITRATE_DNLINK			UMTSC_SIGN_DATA_RATE/1000
#define UMTSC_SIG_QOS_BLOCK_ERROR_RATE				UMTSC_SIGN_BLER
#define UMTSC_SIG_QOS_TRAF_CLASS					UMTSC_QOS_SIG_INDEX
#define UMTSC_SIG_QOS_DELIVERY_ORDER				1
#define UMTSC_SIG_QOS_DELIVERY_ERRONEOUS			0
#define UMTSC_SIG_QOS_MAX_SDU_SIZE					1500
#define UMTSC_SIG_QOS_TRANSFER_DELAY				65535
#define UMTSC_SIG_QOS_PRIORITY_LEVEL				1
#define UMTSC_SIG_QOS_PREEMPT_CAPABLE				1
#define UMTSC_SIG_QOS_PREEMPT_VULNERABLE			0
#define UMTSC_SIG_QOS_QUEUING_ALLOWED				0
#define UMTSC_SIG_QOS_GUARANTEED_BITRATE_UPLINK		UMTSC_SIG_QOS_MAX_BITRATE_UPLINK
#define UMTSC_SIG_QOS_GUARANTEED_BITRATE_DOWNLINK	UMTSC_SIG_QOS_MAX_BITRATE_DNLINK


/* Admission Control Settings for Signaling	*/
#define UMTSC_SIG_ADM_CNTL_U_FE				0.5714
#define UMTSC_SIG_ADM_CNTL_VOIC_FAC			1.0
#define UMTSC_SIG_ADM_CNTL_U_OVHEAD			0.0
#define UMTSC_SIG_ADM_CNTL_AVG_SCTR_USR		1.3
#define UMTSC_SIG_ADM_CNTL_D_POWALLOC		0.33
#define UMTSC_SIG_ADM_CNTL_D_OVHEAD			0.0

/* Perishability for Signaling Messages.	*/
#define UMTSC_SIG_MSG_PERISHABILITY	3

/* Define Puncturing Limit.					*/
#define UMTSC_PUNCTURING_LIMIT		0.853

/* MM States */
#define DETACHED					0
#define IDLE						1
#define CONNECTED					2

/* Session status.							*/
#define ACTIVE						1
#define PASSIVE						0

/* Message Type for msgs between SGSN and	*/
/* GGSN. 									*/
#define DATA						500
#define PAGING						501

/* Message type between CLIENT and GMM at	*/
/* UE.										*/
#define VOICE_SETUP					203
#define VOICE_CONNECT				204

/* Message type between SGSN and GTP at 	*/
/* SGSN.									*/
#define GTP_REQUEST					205
#define GTP_RESPONSE				206

/* Define parameter FD_UTrTYPE options.		*/
#define DCH							0
#define RACH						1
#define CPCH						2

/* Define parameter FD_DTrTYPE options.		*/
#define FACH						1
#define DSCH						2

/* Constants used in computing message		*/
/* sizes:									*/
/* Size of SUFI sub-fields in bits.			*/
#define	UMTSC_SIZE_SUFI_TYPE		4
#define	UMTSC_SIZE_SUFI_LENGTH		4
#define	UMTSC_SIZE_SUFI_SN			12
#define	UMTSC_SIZE_SUFI_L			4
#define	UMTSC_SIZE_SUFI_SN_MRW		12
#define UMTSC_SIZE_SUFI_N			4
#define	UMTSC_SIZE_SUFI_SN_ACK		12
#define	UMSTC_SIZE_RLC_D_C			1
#define	UMTSC_SIZE_RLC_PDU_TYPE		3

/* Size of "mode" field used in many UMTS	*/
/* packet formats.							*/
#define UMTSC_SIZE_MODE				1
				
/* Maximum value of the RRC Transaction ID	*/
/* field which has a size of 2 bits.		*/
#define	UMTSC_MAX_RRC_TRANS_ID		0x3
				
/* Special address values.					*/
#define	UMTSC_UNSET_PDP_ADDR		0
#define UMTSC_UNSET_PTMSI			-1

/* Special values for undefined information.*/
#define	UMTSC_UNDEFINED_QOS_CLASS	-2

/* The size of the spead code domain per	*/
/* UTRAN.									*/
#define	UMTSC_NUM_SPREAD_CODES		500

/* Numbers of different channel types. 		*/
#define	UMTSC_NB_PRE_RACH_CHNLS		1
#define	UMTSC_NB_RACH_CHNLS			1
#define UMTSC_NB_CPCH_CHNLS         1
#define UMTSC_NB_AICH_CHNLS         1
#define UMTSC_NB_FACH_CHNLS         1
#define UMTSC_NB_DSCH_CHNLS         1
#define UMTSC_NB_PAG_CHNLS          1
#define UMTSC_NB_SIGN_CHNLS_PER_UE	1
#define UMTSC_NB_DCH_CHNLS_PER_UE   5
#define UMTSC_NB_RBS_PER_TRCHNL     1

/* Size constants used in array				*/
/* declarations.							*/
#define UMTSC_NUM_QOS_CLASSES				5
#define	UMTSC_NUM_TOS_CLASSES				8
#define	UMTSC_NUM_ACCESS_SERVICE_CLASSES	8

/* Traffic loss limits for RLC modes.		*/
#define UMTSC_AM_TRAFFIC_LOSSES_LIMIT	0.12    
#define UMTSC_UM_TRAFFIC_LOSSES_LIMIT	0.05    

/* PDU transmission priority for RLC/MAC.	*/
#define UMTSC_RETX_DATA_PRIORITY		1003.0
#define UMTSC_STATUS_REPORT_PRIORITY	1002.0
#define	UMTSC_SEGMENTED_DATA_PRIORITY	1001.0

/* Relative spreading codes of preamble		*/
/* RACH and AICH channels within their		*/
/* cells.									*/
#define	UMTSC_AICH_SPREAD_CODE		(UMTSC_NUM_SPREAD_CODES - UMTSC_NB_PRE_RACH_CHNLS)
#define UMTSC_PRE_RACH_SPREAD_CODE	UMTSC_AICH_SPREAD_CODE

/* Derived limits on number of Channels.	*/
#define     UMTSC_MAX_NB_UL_PHYCHNLS	((UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE) * UMTSC_MAX_ACTIVE_SET_SIZE)

#define		UMTSC_MAX_NB_TRCHNLS		250

#define     UMTSC_NB_DL_UE_PHYCHNLS		(UMTSC_NB_FACH_CHNLS + UMTSC_NB_DSCH_CHNLS + \
									 	UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE)
/* Special values for special/initial cases.	*/
#define		UMTSC_NOT_CONNECTED		-1

#define     UMTSC_INVALID_PKT_ID    -2

/* Macro definitions.							*/
#define		UMTS_MAX_MACRO(X,Y)		((X) > (Y) ? (X) : (Y))	
#define		UMTS_MIN_MACRO(X,Y)		((X) > (Y) ? (Y) : (X))
#define		UMTS_SQUARE_MACRO(X)		(X * X)

/* Environment Types							*/
#define	UMTSC_VEHICULAR_OUTDOOR					0
#define	UMTSC_PEDESTRIAN_OUTDOOR				1
#define	UMTSC_INDOOR_OFFICE						2
#define	UMTSC_HATA_SMALL_TO_MEDIUM_CITY			3
#define	UMTSC_HATA_LARGE_CITY					4


#define	UMTSC_FREE_SPACE						5

/* Interference related paramenets				*/
#define	UMTSC_TX_MAX_BINS				   16

/* Define the step size for the power control	*/
/* algorithm in terms of dB.					*/
#define	EB_NO_STEP_SIZE	1.0

/* Earth Radius */
#define UMTSC_METERS_R 		6.38e6
#define UMTSC_MILES_R		3956

/* This represents the maximum number of DSCH	*/
/* connections allowed for a single DSCH.		*/	
#define UMTSC_MAX_DSCH_CONN 16

/* This represents the offset for the channel	*/
/* (stream)	indexing due to the ATM stream from	*/
/* various UMTS modules to the corresponding	*/
/* ATM stack at the node model level of the		*/
/* project.										*/
#define UMTSC_ATM_STRM_OFFSET 1

/* This represents the stream index of a		*/
/* repeater to which a Node-B delivers copy		*/
/* downlink packets.							*/
/* Repeater delivers to Node-B on same stream.	*/
#define	UMTSC_NODE_B_TO_REPEATER_STRM	5

/* These represent values to indicate that at	*/
/* no valid value for an IMSI/PTMSI or QoS		*/
/* class.										*/	
#define UMTSC_QOS_UNDEF  -100
#define UMTSC_IMSI_UNDEF -100

/* This indicates that a common or shared 		*/
/* channel profile does not include a			*/
/* connection for this UE.						*/
#define UMTSC_CONN_INACTIVE -1

/* This marks the highest number that we can	*/
/* reach for a send count before we bring the	*/
/* values for each QoS class down by this value.*/
#define UMTSC_SEND_COUNT_CEIL 1000000.0

/* These serve as identification for ATM based 	*/
/* node types in the UMTS network.				*/
#define NODE_TYPE_NON_UMTS	-1
#define NODE_TYPE_SGSN  	0
#define NODE_TYPE_NODEB 	1
#define NODE_TYPE_RNC		2

/* Define NBAP UDP Port 						*/
#define	UMTSC_NBAP_UDP_PORT		2007

/* Define types that enumerate the transport 	*/
/* interfaces of the Node-B to the UTRAN		*/
#define	UMTSC_ATM_IUB_IFACE		0
#define	UMTSC_IP_IUB_IFACE		1

/* Indicates if inter-RNC handovers are 		*/
/* suported.									*/
#define UMTSC_INTER_RNC_HANDOVER_SUPPORTED	OPC_FALSE

/* Maximum size for a TEID string.				*/
#define UMTSC_TEID_STR_SIZE IPC_ADDR_STR_LEN + 3

/** Constants used by PDCP header compression.	**/

/* Size in bits of the TCP/IP headers that can	*/
/* be compressed (TCP + IP).					*/
#define UMTSC_TCP_IP_COMPRESSABLE_HEADER_SIZE		320

/* Size in bits of the UDP/IP headers that can	*/
/* be compressed (UDP + IP).					*/
#define UMTSC_UDP_IP_COMPRESSABLE_HEADER_SIZE		224

/* Size in bits of the UDP/IP headers that can	*/
/* be compressed (UDP + IP).					*/
#define UMTSC_INVALID_COMPRESSABLE_HEADER_SIZE		0

/* Minumum compressed size in bits for a TCP/IP	*/
/* header.										*/
#define UMTSC_MINIMUM_TCP_IP_COMPRESSABLE_SIZE		32

/* Minumum compressed size in bits for a UDP/IP	*/
/* header.										*/
#define UMTSC_MINIMUM_UDP_IP_COMPRESSABLE_SIZE		16

/* Maximum compression ratio for TCP/IP header.	*/
#define UMTSC_MAX_TCP_IP_COMPRESSION_RATIO		UMTSC_MINIMUM_TCP_IP_COMPRESSABLE_SIZE/UMTSC_TCP_IP_COMPRESSABLE_HEADER_SIZE

/* Maximum compression ratio for UDP/IP header.	*/
#define UMTSC_MAX_UDP_IP_COMPRESSION_RATIO		UMTSC_MINIMUM_UDP_IP_COMPRESSABLE_SIZE/UMTSC_UDP_IP_COMPRESSABLE_HEADER_SIZE

/** Enumerated Types.							**/

/* Protocol Discriminator values.				*/
typedef enum UmtsT_Protocol_Discriminator
	{
	UmtsC_Group_Call_Control,
	UmtsC_Broadcast_Call_Control,
	UmtsC_PDSS1,
	UmtsC_Call_Related_SS,
	UmtsC_LLC,
	UmtsC_MM,
	UmtsC_RR,
	UmtsC_GMM,
	UmtsC_SMS,
	UmtsC_GSM,
	UmtsC_Non_Call_Related_SS,
	UmtsC_Location_Service
	} UmtsT_Protocol_Discriminator;

/* UMTS message types used by UMTS protocols.		*/
typedef enum UmtsT_Message_Id
	{
	/* Initialization value.						*/
	UmtsC_Message_Id_Not_Set = -1,

	/* GMM: GPRS Mobility Management.				*/
	UmtsC_Gmm_Attach_Request = 0,
	UmtsC_Gmm_Attach_Accept,
	UmtsC_Gmm_Attach_Complete,
	UmtsC_Gmm_Attach_Reject,
	UmstC_Gmm_Detach_Request,
	UmtsC_Gmm_Detach_Accept,
	UmtsC_Gmm_Service_Request = 18,
	UmtsC_Gmm_Service_Accept,
	UmtsC_Gmm_Service_Reject,

	/* GSM: GPRS Session Management.				*/
	UmtsC_Gsm_Activate_PDP_Request = 31,
	UmtsC_Gsm_Activate_PDP_Reject,
	UmtsC_Gsm_Activate_PDP_Accept,
	UmtsC_Gsm_Activate_Sec_PDP_Request,
	UmtsC_Gsm_Activate_Sec_PDP_Reject,
	UmtsC_Gsm_Activate_Sec_PDP_Accept,
	UmtsC_Gsm_Request_PDP_Activation,
	UmtsC_Gsm_Request_PDP_Activation_Reject,
	UmtsC_Gsm_Modify_PDP_Request_To_UE,
	UmtsC_Gsm_Modify_PDP_Accept_From_UE,
	UmtsC_Gsm_Modify_PDP_Request_From_UE,
	UmtsC_Gsm_Modify_PDP_Accept_To_UE,
	UmtsC_Gsm_Modify_PDP_Reject,
	UmtsC_Gsm_Deactivate_PDP_Request,
	UmtsC_Gsm_Deactivate_PDP_Accept,

	/* RANAP: Radio Acess Network Application Part.	*/
	UmtsC_Ranap_RAB_Assignment_Request = 50,
	UmtsC_Ranap_RAB_Assignment_Response,
	UmtsC_Ranap_RAB_Modification_Request,
	UmtsC_Ranap_RAB_Release_Request,

	/* RRC: Radio Resource Control.					*/
	UmtsC_Rrc_RB_Setup = 54,
	UmtsC_Rrc_RB_Setup_Complete,
	UmtsC_Rrc_RB_Setup_Failure,
	UmtsC_Rrc_RB_Reconfig,
	UmtsC_Rrc_RB_Reconfig_Complete,
	UmtsC_Rrc_RB_Reconfig_Failure,
	UmtsC_Rrc_RB_Release,
	UmtsC_Rrc_RB_Release_Complete,
	UmtsC_Rrc_RB_Release_Failure,
	UmtsC_Rrc_Connection_Setup,
	UmtsC_Rrc_Measurement_Report,
	UmtsC_Rrc_Active_Set_Update,
	UmtsC_Rrc_Active_Set_Update_Complete,
	UmtsC_Rrc_Phy_Chnl_Reconfigure,
	UmtsC_Rrc_Phy_Chnl_Reconfigure_Complete,

	/* NBAP: Node-B Application Part.				*/
	UmtsC_Nbap_RL_Add_Request,
	UmtsC_Nbap_RL_Add_Response,
	UmtsC_Nbap_RL_Delete_Request,
	UmtsC_Nbap_RL_Delete_Response,
	UmtsC_Nbap_RL_Recfg_Request,
	UmtsC_Nbap_RL_Recfg_Response,

	/* L1: Layer 1 (physical layer) packet.			*/
	UmtsC_L1_Data_Packet,
	UmtsC_L1_Clock_Packet,

	/* CRLC: Configure Radio Link Control.			*/
	UmtsC_Crlc_Config_Elements = 503,
	UmtsC_Crlc_Reconfig_Elements,
	UmtsC_Crlc_Radio_Link_Add,
	UmtsC_Crlc_Active_Set_Add,
	UmtsC_Crlc_Active_Set_Remove,
	UmtsC_Crlc_Active_Set_Replace,

	/* GTP: GPRS Tunneling Protocol.				*/
	/* This values are use to comunicate with the 	*/
	/* GTP process only, the real values for GTP	*/
	/* messages are	defined in umts_gtp_support.h.	*/
	UmtsC_Gtp_Pdp_Context_Response = 600,
	UmtsC_Gtp_Pdp_Notification_Request,
	UmtsC_Gtp_Pdp_Notification_Response
	} UmtsT_Message_Id;

/* RLC Mode supported: transparent mode,			*/
/* acknowledged mode, and unacknowledged mode.		*/
typedef enum UmtsT_Rlc_Mode
	{
	UmtsC_Rlc_TrM,
	UmtsC_Rlc_UM,
	UmtsC_Rlc_AM
	} UmtsT_Rlc_Mode;

/* RLC SDU Discard Mode definition.					*/
typedef enum UmtsT_Rlc_Sdu_Discard_Mode
	{
	UmtsC_Rlc_Timer_Based_Explicit,
	UmtsC_Rlc_Timer_Based_No_Explicit,
	UmtsC_Rlc_Max_DAT_Retransmission,
	UmtsC_Rlc_No_Discard
	} UmtsT_Rlc_Sdu_Discard_Mode;

/* Type of Coding Scheme.							*/
typedef enum UmtsT_Rlc_Coding_Type
	{
	UmtsC_Rlc_Convolutional,
	UmtsC_Rlc_Turbo_Code
	} UmtsT_Rlc_Coding_Type;

/* Rate of Coding.									*/
typedef enum UmtsT_Rlc_Coding_Rate
	{
	UmtsC_Rlc_Rate_Half,
	UmtsC_Rlc_Rate_Third,
	UmtsC_Rlc_Rate_Fourth
	} UmtsT_Rlc_Coding_Rate;
	
/* GPRS Attach Type and Attach Result options used	*/
/* by GMM.											*/
typedef enum UmtsT_Gmm_Attach_Type
	{
	UmtsC_Gmm_GPRS_Attach,
	UmtsC_Gmm_GPRS_Attach_While_IMSI_Attach,
	UmtsC_Gmm_Combined_GPRS_IMSI_Attach
	} UmtsT_Gmm_Attach_Type;

/* Radio Access Bearer types used in RRC messages.	*/
typedef enum UmtsT_Rrc_Rab_Type
	{
	UmtsC_Rab_Setup,
	UmtsC_Rab_Modified,
	UmtsC_Rab_Released,
	UmtsC_Rab_Queued,
	UmtsC_Rab_Failed_Setup,
	UmtsC_Rab_Failed_Modified,
	UmtsC_Rab_Failed_Released
	} UmtsT_Rrc_Rab_Type;

/* Handover status of UE used in the RNC context.	*/
typedef enum UmtsT_Utran_Handover_Status
    {
    UmtsC_No_Handover,
    UmtsC_Hard_Handover,
    UmtsC_Soft_Handover_1A,
    UmtsC_Soft_Handover_1B,
    UmtsC_Soft_Handover_1C
    } UmtsT_Utran_Handover_Status;

/* E/R value used in configuration messages between	*/
/* GMM and RLC/MAC.									*/
typedef enum UmtsT_E_R_Value
	{
	UmtsC_E_R_Establishment,
	UmtsC_E_R_Release,
	UmtsC_E_R_Reconfiguration
	} UmtsT_E_R_Value;

/* SM Cause value used in the Activate PDP Context	*/
/* Reject messages from SGSN to UE.					*/
typedef enum UmtsT_Sm_Cause_Value
	{
	UmtsC_Insufficient_Resources,
	UmtsC_Unknown_PDP_Addr_Or_Type,
	UmtsC_Regular_Deactivation,
	UmtsC_QoS_Not_Accepted,
	UmtsC_NSAPI_Already_Used
	} UmtsT_Sm_Cause_Value;

/* GMM Cause value used in the Service Reject		*/
/* messages from SGSN to UE.						*/
typedef enum UmstT_Gmm_Cause_Value
	{
	UmtsC_No_PDP_Context_Active,
	UmtsC_Msg_Type_Not_Comp_With_Prot_State
	} UmstT_Gmm_Cause_Value;

 
 /* Cause value used in RANAP RAB Release Request	*/
 /* packets from UTRAN to SGSN.						*/
 typedef enum UmtsT_Ranap_Cause_Value
	 {
	 UmtsC_RAB_Preempted,
	 UmtsC_Tqueuing_Expity,
	 UmtsC_User_Inactivity,
	 UmtsC_Invalid_RAB_Parameter,
	 UmtsC_Max_Bitrate_Not_Available,
	 UmtsC_Req_Max_Bitrate_DL_Not_Available,
	 UmtsC_Req_Max_Bitrate_UL_Not_Available,
     UmtsC_Req_Gua_Bitrate_Not_Available,
  	 UmtsC_Req_Gua_Bitrate_DL_Not_Available,
	 UmtsC_Req_Gua_Bitrate_UL_Not_Available,
	 UmtsC_Req_Transfer_Delay_Not_Available,
	 UmtsC_Invalid_RAB_Id,
	 UmtsC_No_Remaining_RAB,
	 UmtsC_Normal_Release,
	 UmtsC_T3386_Expity,
	 UmtsC_Connection_With_Ue_Lost = 46	 
	 } UmtsT_Ranap_Cause_Value;

/* User Plane (UP) Mode value used in the RAB		*/
/* Assignment Request packets from SHSN to UTRAN.	*/
typedef enum UmtsT_Up_Mode_Value
	{
	UmtsC_Transparent,
	UmtsC_Support
	} UmtsT_Up_Mode_Value;

/* Type value used in the GMM Service Request		*/
/* from UE to SGSN.									*/
typedef enum UmtsT_Service_Type_Value
	{
	UmtsC_Type_Signalling,
	UmtsC_Type_Data,
	UmtsC_Type_Paging_Response
	} UmtsT_Service_Type_Value;

/* D/C field value used in RLC AM PDUs.				*/
typedef enum UmtsT_D_C_Value
	{
	UmtsC_C 		= 0x0,
	UmtsC_D			= 0x1
	} UmtsT_D_C_Value;

/* PDU Type value used in RLC PDUs.                 */
typedef enum UmtsT_Rlc_Pdu_Type
	{
	UmtsC_Status    = 0x0,
	UmtsC_Reset     = 0x1,
	UmtsC_Reset_Ack = 0x2
	} UmtsT_Rlc_Pdu_Type;

/* SUFI type used to identify SUFIs in RLC Satus	*/
/* PDUs.											*/
typedef enum UmtsT_Sufi_Type
	{
	UmtsC_NO_MORE = 0x0,
	UmtsC_WINDOW  = 0x1,
	UmtsC_ACK     = 0x2,
	UmtsC_LIST    = 0x3,
	UmtsC_BITMAP  = 0x4,
	UmtsC_Rlist   = 0x5,
	UmtsC_MRW     = 0x6,
	UmtsC_MRW_ACK = 0x7
	} UmtsT_Sufi_Type;

/* Value type for LIST SUFI.						*/
typedef struct UmtsT_List_Sufi_Value
	{
	int				length;
	int*			SN_array_ptr;
	} UmtsT_List_Sufi_Value;

/* Value type for ACK SUFI.							*/
typedef struct UmtsT_Ack_Sufi_Value
	{
	unsigned int	LSN;
	} UmtsT_Ack_Sufi_Value;
	
/* Value type for MRW SUFI.							*/
typedef struct UmtsT_Mrw_Sufi_Value
	{
	int				length;
	int*			SN_MRW_array_ptr;
	} UmtsT_Mrw_Sufi_Value;
	
/* Value type for MRW ACK SUFI.						*/
typedef struct UmtsT_Mrw_Ack_Sufi_Value
	{
	unsigned int	SN_ACK;
	int				N;
	} UmtsT_Mrw_Ack_Sufi_Value;
	
/* Union for different SUFI value types.			*/
typedef union UmtsT_Sufi_Value
	{
	UmtsT_List_Sufi_Value		list_value;
	UmtsT_Ack_Sufi_Value		ack_value;
	UmtsT_Mrw_Sufi_Value		mrw_value;
	UmtsT_Mrw_Ack_Sufi_Value	mrw_ack_value;
	} UmtsT_Sufi_Value;
	
/* Generic data structure for all SUFI types.		*/
typedef struct UmtsT_Sufi
	{
	UmtsT_Sufi_Type		type;
	UmtsT_Sufi_Value	value;
	} UmtsT_Sufi;
	
/* Status information used in defining the PDP		*/
/* states at UEs and SGSNs.							*/
typedef enum UmtsT_Pdp_Status
	{
	UmtsC_Inactive,
	UmtsC_Active
	} UmtsT_Pdp_Status;

/* Communication direction over the radio interface.*/
typedef enum UmtsT_Comm_Direction
	{
	UmtsC_Downlink,
	UmtsC_Uplink
	} UmtsT_Comm_Direction;

/* Event types used in the measurement reports from	*/
/* UE to RNC.										*/
typedef enum UmtsT_Meas_Report_Event_Type
	{
	UmtsC_1A,
	UmtsC_1B,
	UmtsC_1C
	} UmtsT_Meas_Report_Event_Type;

/* Remote interrupt codes used from UE GMM module	*/ 
/* to UE layer-1 manager module. The fist 4 bits of	*/
/* the code defines the purpose of the interrupt	*/
/* and the remaining 28 bits provide additional		*/
/* necessary information (like the cell ID indices	*/
/* of the replaced Node-B in the event of type 1C).	*/
typedef enum UmtsT_Gmm_L1mgr_Remote_Code
	{
	UmtsC_Attach_Code = 0x00000000,
	UmtsC_1A_Code     = 0x10000000,
	UmtsC_1B_Code	  = 0x20000000,
	UmtsC_1C_Code	  = 0x30000000,
	UmtsC_1C_HH_Code  = 0x40000000
	} UmtsT_Gmm_L1mgr_Remote_Code;

/* Define the related masks and constants.          */
#define UMTSC_REMOTE_CODE_INFO_SIZE     		28
#define UMTSC_REMOTE_CODE_GET_UE_PARAMS			29
#define UMTSC_REMOTE_CODE_EVENT_MASK    		0xF0000000
#define UMTSC_REMOTE_CODE_INFO_MASK		    	0x0FFFFFFF
#define	UMTSC_REMOTE_CODE_1C_OLD_CELL_MASK		0x0FFFC000
#define	UMTSC_REMOTE_CODE_1C_NEW_CELL_MASK		0x00003FFF

/* Define channel configuration enumeration.		*/
typedef enum UmtsT_Chnl_Config
	{
	UmtsC_Dl_Chnl_Cnfg_Dch                          = 0,
	UmtsC_Dl_Chnl_Cnfg_Dsch                         = 1,
    UmtsC_Dl_Chnl_Cnfg_Dsch_If_Rab_Request_Queued   = 2,
	UmtsC_Dl_Chnl_Cnfg_Dsch_If_Rab_Request_Rejected = 3,
	UmtsC_Dl_Chnl_Cnfg_Fach                         = 4,
    UmtsC_Ul_Chnl_Cnfg_Dch                          = 10,
	UmtsC_Ul_Chnl_Cnfg_Rach                         = 11,
	UmtsC_Ul_Chnl_Cnfg_Cpch                         = 12
	} UmtsT_Chnl_Config;

/** Common data structures shared by UMTS models.	**/

/* Define UMTS QoS types.							*/
typedef enum UmtsT_Qos
	{
	UmtsC_Qos_0			= 0,
	UmtsC_Qos_1			= 1,
	UmtsC_Qos_2			= 2,
	UmtsC_Qos_3			= 3,
	UmtsC_Qos_Sig_Index	= 4
	} UmtsT_Qos;

typedef enum UmtsT_Rach_Aich_Msg
	{
	UmtsC_Rach_Aich_None	= -1,
	UmtsC_Rach_Aich_Nack	=  0,
	UmtsC_Rach_Aich_Ack		=  1
	} UmtsT_Rach_Aich_Msg;

/* Values used for communication between P-RACH	*/
/* and RLC/MAC.									*/
typedef enum UmtsT_Rlc_Rach_Msg
	{
	UmtsC_Phy_Access_Granted	= 100,
	UmtsC_Phy_Access_Denied		= 101
	} UmtsT_Rlc_Rach_Msg;

/* Define values to represent the UE cell states.   */
typedef enum UmtsT_Ue_Cell_State
	{
	UmtsC_Ue_Cell_FACH = 0,
	UmtsC_Ue_Cell_DCH  = 1
	} UmtsT_Ue_Cell_State;

typedef enum UmtsT_Common_Shared_Chnl_Ue_Id_Type
	{
	UmtsC_C_Rnti = 0,
	UmtsC_U_Rnti = 1
	} UmtsT_Common_Shared_Chnl_Ue_Id_Type;

/* Pathloss computation mode: (1) Distance-based;	*/
/* (2) Data read form pathloss data files.			*/ 
typedef enum UmtsT_Pathloss_Comp_Mode
	{
	UmtsC_Pathloss_Dist_Based,
	UmtsC_Pathloss_Datafile_Based,
	UmtsC_Pathloss_Dummypacket_Based
	} UmtsT_Pathloss_Comp_Mode;

/* Data structures that are used by client module	*/
/* parent process to pass session information to	*/
/* its child processes during invocations.			*/
typedef struct UmtsT_Client_Called_Attr
	{
	OmsT_Dist_Handle			lull_pkt_size_dist_dptr;
	OmsT_Dist_Handle			lull_intarvl_dist_dptr;
	OmsT_Dist_Handle			lull_dur_dist_dptr;
	OmsT_Dist_Handle			burst_pkt_size_dist_dptr;
	OmsT_Dist_Handle			burst_intarvl_dist_dptr;
	OmsT_Dist_Handle			burst_dur_dist_dptr;
	int							caller_qos_type;
	char						caller_app_type[256];
	int							caller_id;
	double						caller_duration;
	} UmtsT_Client_Called_Attr;

typedef struct UmtsT_Client_Session_Info
	{
	int             			qos_type;
	int             			sess_type;
	double          			sess_start_time;
	double          			sess_stop_time;
	OmsT_Dist_Handle			sess_intarvl_dist_ptr; /*OmsT_Dist_Handle*/
	OmsT_Dist_Handle   			sess_dur_dist_ptr;
	OmsT_Dist_Handle   			lull_intarvl_dist_ptr;
	OmsT_Dist_Handle  			lull_dur_dist_ptr;
	OmsT_Dist_Handle  			lull_pkt_size_dist_ptr;
	OmsT_Dist_Handle  			burst_intarvl_dist_ptr;
	OmsT_Dist_Handle  			burst_dur_dist_ptr;
	OmsT_Dist_Handle  			burst_pkt_size_dist_ptr;
	int             			dest_addr;
	double          			duration;
	UmtsT_Client_Called_Attr*	called_attribs_ptr;
	char						app_type[256];
	Boolean						peer_to_peer_comm;
	} UmtsT_Client_Session_Info;  

/* Data structures that are used by UE rlc layer	*/
/* and UTRAN rlc layer to group variables used to	*/
/* to support a particular RLC mode: transparent,	*/
/* unacknowledged, or acknowledged					*/
typedef struct UmtsT_Rlc_Ordered_Config
	{
	int									RB_ID;
	int									tx_window_size;
	int									rx_window_size;
	int									seg_ind;
	int									in_seq_delivery;
	UmtsT_Rlc_Mode						u_rlc_mode;
	UmtsT_Rlc_Mode						d_rlc_mode;
	UmtsT_Rlc_Mode						u_rlc_mode_rach;
	UmtsT_Rlc_Mode						d_rlc_mode_fach;
	double								timer_rst;
	int									max_rst;
	UmtsT_Rlc_Sdu_Discard_Mode			SDU_discard_mode;
	double								timer_mrw;
	double								timer_discard;
	int									max_mrw;
	int									max_dat;
	int									poll_window;
	Boolean								missing_PU_ind;
	double								timer_status_prohibit;
	double								timer_status_periodic;
	double								timer_poll_periodic;
	double								last_rx_time;
	Boolean								last_retx_PDU_poll;
	Boolean								last_tx_PDU_poll;
	int									poll_SDU;
	int									poll_PDU;
	double								timer_poll;
	double								timer_poll_prohibit;
	int									u_TrChnl_type;
	double								u_spreadfactor;
	int									u_time_intvl;		/* TTI in mseconds */
	double								u_info_data_rate;	/* kbps */
	UmtsT_Rlc_Coding_Type				u_coding_type;
	UmtsT_Rlc_Coding_Rate				u_coding_rate;
	int									u_CRC_size;
	int									u_rate_match;
	double								d_spreadfactor;
	int									d_TrChnl_type;
	int									d_time_intvl;
	double								d_info_data_rate;	/* kbps */
	UmtsT_Rlc_Coding_Type				d_coding_type;
	UmtsT_Rlc_Coding_Rate				d_coding_rate;
	int									d_CRC_size;
	int									d_rate_match;
	double								spread_code;  
	int									spread_code_arr [UMTSC_MAX_ACTIVE_SET_SIZE];
	double								u_chnl_data_rate;	/* number of bits per 10 ms frame on  channel (in kbps) */
	double								d_chnl_data_rate;	/* number of bits per 10 ms frame on  channel (in kbps) */
	double								block_error_rate;
	double								current_bler;
	UmtsT_Common_Shared_Chnl_Ue_Id_Type	ue_id_type;
	Boolean								concat_enabled_f;
	} UmtsT_Rlc_Ordered_Config;

/* Data structure used within the measurement		*/
/* reporting criteria field of the RRC connection	*/
/* setup message.									*/
typedef struct UmtsT_Measure_Report_Criteria
	{
	Boolean						soft_handover_support;
	int							max_active_set_count;
	double						macro_diversity_threshold;
	double						macro_diversity_hysteresis;
	double						replacement_hysteresis;
	} UmtsT_Measure_Report_Criteria;
	
/* Data structures that are used by UE gmm layer,	*/
/* and UTRAN to group variables used to define a	*/
/* QoS profile.										*/
typedef struct UmtsT_Allocation_Priority
	{
	int							priority_level;
	int							preemption_capability;
	int							preemption_vulnerability;
	int							queuing_allowed;
	} UmtsT_Allocation_Priority;

/* This structure is used to keep RLC.MAC traffic measurements.							*/
typedef struct UmtsT_Rlc_Mac_Traffic_Measurements
	{
	float bits_rcvd;
	float bits_dropped;
	}  UmtsT_Rlc_Mac_Traffic_Measurements;

typedef struct UmtsT_Qos_Profile
	{
	int							traffic_class;
	int							delivery_order;
	int							delivery_erroneous_SDU;
	OpT_Packet_Size				max_SDU_size;
	double						max_bitrate_uplink;
	double						max_bitrate_downlink;
	double						block_error_rate;
	double						transfer_delay;
	UmtsT_Allocation_Priority	priority;
	double                      guaranteed_bitrate_uplink;
	double                      guaranteed_bitrate_downlink;
	double                      current_bitrate_uplink;
	double                      current_bitrate_downlink;
	} UmtsT_Qos_Profile;

/* Data structures used for QoS renegotiation       */
typedef struct UmtsT_Qos_Negotiation_Profile
    {
    int                         traffic_class;
    double                      bitrate_uplink;
    double                      bitrate_downlink;
    } UmtsT_Qos_Negotiation_Profile;
    
/* Data structures used to define Radio Network		*/
/* Control (RNC) and Radio Bearer (RAB) contexts	*/
/* used at the UTRAN.								*/
typedef struct UmtsT_Utran_Rab_Context
	{
	int							RAB_id;
	int							PDP_type;
	int							TEID;
	int							GTP_SND;
	int							GTP_SNU;
	UmtsT_Qos_Profile			QoS;
	UmtsT_Qos_Negotiation_Profile QoS_Neg;			                   /* QoS to be negotiated									     */
	double						u_cap;
	double                      u_cap_min;                             /* Minimal downlink capacity possibly occupied by a user      */
	double						d_denom_bi;
	double						d_denom_bi_min;                        /* Minimal uplink capacity possibly occupied by a user        */
	Boolean						RAB_setup_f;
	Boolean						RL_active_f; 
	Boolean						RANAP_proc_f;
	Boolean						force_release_f;
	int							preempt_cell_index;
	int							sh_rl_req_count;
	List*						rl_response_lptr;	
	int							Nb_RBs;
	UmtsT_Rlc_Ordered_Config	d_config;
	int							release_attempts_count;
	Boolean						RAB_releasing_f;	
	Boolean						RAB_preempted_f;
    Boolean                     RAB_reneg_f;                            /* Indicates that this RAB is being renegotiated.            */
    Boolean                     RAB_reneg_downgrade_f;                  /* Indicates that this RAB has been renegotiated to loose QOS*/
	Boolean						discard_log_f;
	UmtsT_Rlc_Mac_Traffic_Measurements traffic;
	double						req_insert_time;	
	} UmtsT_Utran_Rab_Context;

typedef struct UmtsT_Utran_Rnc_Context
	{
	int							IMSI;
	int							global_ue_index;
	int							UE_capab;
	UmtsT_Utran_Rab_Context		RABc [UMTSC_NUM_QOS_CLASSES];
	int							Nb_Signaling_RBs;
	int							PDCP_SND [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE];
	int							PDCP_SNU [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE];
	int							active_set_count;
	UmtsT_Utran_Handover_Status	handover_status;
	int							handover_rrc_trans_id;
    Packet*                     handover_pkptr;
	Packet*						meas_report_pkptr;
	double						last_report_cr_time;
	Boolean						handover_rab_assgn_block;
	OmsT_Buffer_Handle			handover_rab_assgn_queue;
	int							sh_total_rl_req_count;
    int                         cell_id_index_arr [UMTSC_MAX_ACTIVE_SET_SIZE];
	int							pending_rl_reqs_arr [UMTSC_MAX_ACTIVE_SET_SIZE];
	UmtsT_Ue_Cell_State			cell_state;
	int							common_shared_chnl_profile_conn_index [UMTSC_NUM_QOS_CLASSES];
	UmtsT_Rlc_Ordered_Config	s_config;
	UmtsT_Qos_Profile			s_qos_config;
	UmtsT_Rlc_Ordered_Config*	dsch_config;
	UmtsT_Rlc_Ordered_Config*   fach_config;
	IpT_Address 				ue_ip_address;
	} UmtsT_Utran_Rnc_Context;

/* Data structure used to store the AICH attributes.*/
typedef struct UmtsT_Aich_Params
	{
	double		Tpa_slots;
	double 		Tpp_delay;
	double		Tpm_delay;
	} UmtsT_Aich_Params;

/* Data structure used to store the Ramping 		*/
/* Preamble	Cycle parameters.						*/
typedef struct UmtsT_Preamble_Params
	{
	int			cycles_max;
	int			retrans_max;
	double		power_initial;
	double 		power_step;
	double		power_max;
	} UmtsT_Preamble_Params;

/* Data structure used to store the Access Service 	*/
/* Class information. 								*/
typedef struct UmtsT_Rach_Asc	
	{
	UmtsT_Preamble_Params	preamble;
	double					persistency;
	int						low_sub_ch;	
	int						high_sub_ch;
	int						low_sign;
	int						high_sign;
	int						low_backoff;
	int						high_backoff;
	} UmtsT_Rach_Asc;

/* Data structure used to store FACH/RACH info	*/
/* sent from UTRAN to UE during setup.	 		*/
typedef struct UmtsT_Rach_Info
	{
	UmtsT_Rlc_Ordered_Config*	rach_config_ptr;	
	UmtsT_Rach_Asc*				rach_asc_ptr;
	UmtsT_Aich_Params*			aich_timing_ptr;
	int							pre_rach_spread_code;
	} UmtsT_Rach_Info;

/* Data structure use to send contention 		*/
/* information during preamble cycles. Used 	*/
/* with packet "umts_prerach_aich_signal".		*/
typedef struct UmtsT_Rach_Contention_Info
	{
	int		access_slot;
	double	time_to_send;
	int		ue_id;
	} UmtsT_Rach_Contention_Info;

/* Each RLC profile, 'UmtsT_Rlc_Profile', will have	*/
/* a reference to this structure.  If that RLC		*/
/* profile supports a DSCH, that pointer will this	*/
/* structure.										*/
typedef struct UmtsT_Dsch_Rlc_Info
	{
	int		cell_id;			/* This serves as the global cell ID (node-b id) for the DSCH	*/
								/*   profile that owns an instanciation of this structure.		*/
	int		spread_code;		/* This stores the spread code of the DSCH that owns the		*/
								/*   the instatiation of this structure.						*/
	} UmtsT_Dsch_Rlc_Info;

/* Each RLC profile, 'UmtsT_Rlc_Profile', will have	*/
/* a reference to this structure.  If that RLC		*/
/* profile supports a DSCH, that pointer will this	*/
/* structure.										*/
typedef struct UmtsT_Common_Shared_Chnl_Rlc_Info
	{
	int		cell_id;											/* This serves as the global cell ID (node-b id) for the DSCH	*/
																/*   profile that owns an instanciation of this structure.		*/
	int		spread_code;										/* This stores the spread code of the DSCH that owns the		*/
																/*   the instatiation of this structure.						*/
	} UmtsT_Common_Shared_Chnl_Rlc_Info;

/* Data structure to represent RLC profile of each	*/
/* radio access bearer.								*/
typedef struct UmtsT_Rlc_Profile
    {
    unsigned int                VT_S;
    unsigned int                VT_A;
    unsigned int                VT_DAT[4096];
    unsigned int                VT_MS;
    unsigned int                VT_US;
    unsigned int                VT_MRW;
    unsigned int                VR_R;
    unsigned int                VR_H;
    unsigned int                VR_MR;
    unsigned int                VR_US;
    UmtsT_Rlc_Ordered_Config    config_para;
    Evhandle                    Tstatus_prohibit_ev;
    Evhandle                    Tepc_ev;
    int                         Nb_missing_SN;
    int                         missing_SN_ptr[50];
    OpT_Packet_Size             rem_size;
    int                         next_tx_SDU;
    int                         next_rx_SDU;
    OpT_Packet_Size             pdu_size;
	OpT_Packet_Size				u_pdu_size;			
    Boolean                     missing_PU_flag;
    Boolean                     status_report_flag;
    unsigned int                last_ack_nb;
    double                      start_status_prohibit_timer;
    double                      start_status_report_timer;
    Evhandle                    Tstatus_report_ev;
    Boolean                     first_am_pkt;
    int                         ack_nb_repeat;
    int                         pdcp_seq_num[4096];		/* Record PDCP seq_num as a function of PDU seq num: PDCP_seq_num[PDU_seq_num]	*/
    Evhandle                    Tmrw_ev;
    double                      start_Tmrw;
    int                         Nb_discard_PDUsn;
    int                         Nb_discard_SDUsn;
    int                         discard_PDUsn[100];
    Boolean                     status_mrw_sent_flag;
    int                         Nb_outofdate_discard_PDUsn;
    int                         outofdate_discard_PDUsn[100];
	Boolean						preempted;
    int                         qos;
    UmtsT_Utran_Rnc_Context*    rncc_handle;			/* Link to the RNC Context record of the associated UE.							*/
	Boolean						active;					/* This will indicate whether the RNC has actived this profile or not.			*/
	UmtsT_Dsch_Rlc_Info*		dsch_info;				/* This will store data specific to RLC profiles that support a DSCH.			*/
	UmtsT_Common_Shared_Chnl_Rlc_Info* fach_info;		/* This will store data specific to RLC profiles that support a FACH.			*/
	UmtsT_Rlc_Mac_Traffic_Measurements traffic;
    } UmtsT_Rlc_Profile;

/* Data structure to represent "RB with PDCP		*/
/* information" list element used in the "RB		*/
/* information elements" packet field of some RRC	*/
/* messages like Physical Channel Reconfigure.		*/
typedef struct UmtsT_Rrc_RB_Reconfig_Element
	{
	int							RB_ID;
	int							PDCP_SN;
	int							qos;
	int							spread_code;
	int							cell_id_index;
	double						initial_target_ebno;
	} UmtsT_Rrc_RB_Reconfig_Element;

/* Data structure to represent "Radio Link Addition	*/
/* Information" list element used in the RRC Active	*/
/* Set Update messages sent from UTRAN to UE during	*/
/* soft handovers.									*/
typedef struct UmtsT_Rrc_Rl_Add_Info_Element
	{
	int							cell_id_index;
	int							qos_arr [UMTSC_NUM_QOS_CLASSES];
	int							spread_code_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NUM_QOS_CLASSES];
	} UmtsT_Rrc_Rl_Add_Info_Element;
	
/* Data structure used for Node-B context records,  */
/* which are kept in each Node-B node for each      */
/* UE in the served cell.                           */
typedef struct UmtsT_Node_B_Context
	{
	int                         IMSI;
	int                         s_spread_code;
	int                         d_spread_code [UMTSC_NUM_QOS_CLASSES];
	} UmtsT_Node_B_Context;

/* Data structures used to keep track of which 		*/
/* utran is closest to which UE.					*/
typedef struct UmtsT_Ue_Info
	{
	int							imsi;
	int							global_ue_index;
	Objid						node_objid;
	} UmtsT_Ue_Info;

typedef struct UmtsT_List_Ues_Per_Node_B
	{
	int							num_of_ues;
	UmtsT_Ue_Info*				list_of_ues;
	int*						cn_ID;
	int							cn_ID_count;
	int							cell_ID;
	} UmtsT_List_Ues_Per_Node_B;

/* Data structure that is used to provide			*/
/* stathandles of the uplink physical layer			*/
/* channels statistics to the uplink pipeline		*/
/* stages by UEs.                  					*/
typedef struct UmtsT_Ul_Phy_Chnl_Shdls
	{
	Stathandle      tx_power_shdl_arr    [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE];
	Stathandle      rx_power_shdl_arr    [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE];
	Stathandle      target_ebno_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE];
	Stathandle      actual_ebno_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE];
	Stathandle      avg_intfrnc_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + UMTSC_NB_DCH_CHNLS_PER_UE];
} UmtsT_Ul_Phy_Chnl_Shdls;

/* Data structure in the physical layer packet		*/
/* sent on the radio air interface.					*/
typedef struct UmtsT_Physical_Channel_Settings
	{
	int							spread_code;
	int							do_not_drop;
	UmtsT_Comm_Direction		comm_direction;
	double						data_rate;
	double						bler;
	UmtsT_Rlc_Coding_Type		coding_scheme;
	UmtsT_Rlc_Coding_Rate		coding_rate;
	double						sdu_length;
	double						proc_gain;
	int							tti_msec;
	int							qos;
	int							env_type;
	int							nb_floors;
	double						shadow_fad_std;
	Objid						node_objid;
	int							node_b_index;
	int							ue_index;
	int							channel;
	int							current_bin;
	double						interference[8];
	double						avg_interference;
	UmtsT_Ul_Phy_Chnl_Shdls*	ul_phy_chnl_shdls_ptr;
	UmtsT_Chnl_Config           tr_chnl_cfg;            /* Indicate the type of transport channel.  */

	/* Used with repeaters.							*/
	int							last_repeater_index;
	int							num_blers;
	double						actual_ebno;
	double						next_target_ebno;
	Boolean						changed_target_ebno;
	} UmtsT_Physical_Channel_Settings;

/* Stores the information shared by RLC/MAC (parent)*/
/* and RACH (child) processes.						*/
typedef struct UmtsT_Rach_Params
	{
	UmtsT_Rach_Asc					*asc;
	Boolean							rach_idle;
	UmtsT_Aich_Params				*aich;
	UmtsT_Physical_Channel_Settings	*channel_settings_ptr;	
	int								spread_code;			
	double							message_slot_time;
	double							message_power_level;
	int								ue_index;
	} UmtsT_Rach_Params;

/* Data structure of the MAC header in the MAC PDU.	*/
/* See 3GPP TS 25.321 (Release 1999). Not used in	*/
/* the UMTS model phase 1.							*/
typedef struct UmtsT_Mac_Header_Content
	{
	 int						target_channel_type;
	 int						ue_id_type;
	 int						ue_id;
	 int						c_t;
	} UmtsT_Mac_Header_Content;

/** Global Variables.								**/

/* GTP: Home Locator Register database structure	*/
typedef struct UmtsT_Hlr_Record
	{
	IpT_Address					ue_ip_address;
	IpT_Address					sgsn_ip_address;
	} UmtsT_Hlr_Record;

/* Total count of all UEs in the entire network.	*/
extern int		global_ue_count;

/* Total count of all UTRANs in the entire network. */
extern int      global_node_b_count;

/* Total count of all Cells in the entire network. */
extern int      global_cell_count;

/* Total count of all RNCs in the entire network.	*/
extern int		global_rnc_count;

/* Provide a variable to serve as a generic index	*/
/* for a single RNC.								*/
extern int		global_rnc_index;

/* List of GMM process records in the process		*/
/* registry.										*/
extern List*	discovered_gmm_proc_record_lptr;

/* List of UEs closest to UTRANs in entire network.	*/
extern UmtsT_List_Ues_Per_Node_B*	global_list_ues_per_node_b;

/* Array for UE index to UE node object ID mapping.	*/
extern Objid*	global_ue_objid_array;

/* Array for UE index to UE IMSI mapping.			*/
extern int*		global_ue_imsi_array;

/* Array for Node_B index to Node-B object ID		*/
/* mapping.											*/
extern Objid*	global_node_b_objid_array;

/* This serves as an array for all RNC objids.		*/
/* Note that this applies to the RNC processor		*/
/* module of the RNC node, not the node itself.		*/
extern Objid*	global_rnc_objid_array;

/* Array to map cell id indexes to node b indexes.	*/
extern int*		global_list_cellidindex_to_nodebindex;

/* Array to map node b indexes to cell id indexes.	*/
extern int**	global_list_nodebindex_to_cellidindexes;

/* Pipeline and Interference related global spaces 	*/
extern Boolean Global_initializations_done;
extern Boolean Global_Tx_Info_Initializations_done;
extern Boolean Global_Pipeline_Initializations_done;
extern Boolean Global_Node_B_Signaling_Conf_done;
extern int 	Global_Sim_Eff_Mode; 

/* Array to store mapping of cell_id_indexes to RNC	*/
/* IDs of the RNCs that they are connected to. Used	*/
/* to avoid inter-RNC handovers, until they are		*/
/* supported.										*/
extern int*		global_list_cellid_index_to_rnc_id;

/* Flag to determine if memory is already allocated	*/
/* for list or not. Used to avoid inter-RNC 		*/
/* handovers, until they are supported.				*/									
extern Boolean	global_cellid_to_rncid_list_created;

/* Pathloss Mode: distance-based, or dtafile-based.	*/
extern	UmtsT_Pathloss_Comp_Mode	global_pathloss_mode;

/* If pathloss is datafile-based, folder containing	*/
/* the pathloss files.								*/
extern char*						global_pathloss_dir;

/* The following flag is used to determine if the global arrays have been initialized	*/
/* when the dummy packet method is used for initial cell selection.						*/
extern Boolean		Global_dummy_packet_initializations_done;
extern Boolean		Global_dummy_packet_setup_done;

/* Globals to maintain the CN IDs of the UEs and	*/
/* the Node Bs. These are used initially to make	*/
/* sure that UEs are only assigned to Node Bs		*/
/* in the same CN domain (same CN ID). They are 	*/
/* then destroyed.									*/
/* These are declared in umts_support.ex.c			*/
extern int**				global_cell_cnid_list;
extern int* 				global_cell_cnid_count_list;
extern int*					global_ue_cnid_list;

/* Channel status for each transmitter				*/
/* MAX_BINS used as memory per chnl per transmitter */
typedef struct UmtsT_Tx_Chnl_Status
	{
	int		currently_active;
	int		current_bin;
	double	current_ebno_target_dB;
	double	current_tx_power;
	double	proc_gain;
	double	tti_msec;
	double	start [UMTSC_TX_MAX_BINS];
	double	tx_power [UMTSC_TX_MAX_BINS];
} UmtsT_Tx_Chnl_Status;

typedef struct UmtsT_Global_Tx_Info
	{
	int						max_active_ch_index;
	UmtsT_Tx_Chnl_Status    *chnl_status;
	} UmtsT_Global_Tx_Info;

extern UmtsT_Global_Tx_Info* global_ue_tx_info;
extern UmtsT_Global_Tx_Info* global_node_b_tx_info;

typedef struct UmtsT_Ue_Ra_Params 
	{
	double				tx_base_freq_Hz;
	double				tx_bandwidth_Hz;
	double				tx_lambda;
	double				rx_base_freq_Hz;
	double				rx_bandwidth_Hz;
	double				rx_lambda;
    double  			pointing_ref_phi;
    double  			pointing_ref_theta;
    double  			boresight_phi;	
    double  			boresight_theta;	
    void*     			antenna_model_id;
	int					rx_active_set_count;
	int					rx_spread_code_table [UMTSC_MAX_ACTIVE_SET_SIZE - 1] [UMTSC_NB_DL_UE_PHYCHNLS];
    UmtsT_Ue_Cell_State cell_state;
	} UmtsT_Ue_Ra_Params;

typedef struct UmtsT_Node_B_Ra_Params
    {
    double  tx_base_freq_Hz;
    double  tx_bandwidth_Hz;
    double  tx_lambda;
    double  rx_base_freq_Hz;
    double  rx_bandwidth_Hz;
    double  rx_lambda;
	double	cpich_tx_power;
    double  sigma;
    int     env_type;
    int     nb_floors;
	void*  	antenna_model_id;
	double	pointing_ref_phi;
	double	pointing_ref_theta;
    double 	boresight_phi;	
    double 	boresight_theta;	
	double	fach_tx_power;
    } UmtsT_Node_B_Ra_Params;

extern UmtsT_Ue_Ra_Params*     global_ue_params;
extern UmtsT_Node_B_Ra_Params* global_node_b_params;

/* Transmitter and Receiver Antenna Gains   */
/* tagain[ue][nb] and ragain[ue][nb]        */
typedef struct Global_Gain
	{
	double **tagain;
	double **ragain;
	} Global_Gain;

extern Global_Gain* global_uplink_gain;
extern Global_Gain* global_downlink_gain;


/* Connection								*/
typedef struct Global_Connection
	{
	double 		**prop_dist;
	double		**path_loss;
	double 		**shadow_fade;
	double 		**band_overlap;
	Stathandle	*cell_power_status;
	} Global_Connection;

extern Global_Connection* global_uplink_connection;
extern Global_Connection* global_downlink_connection;

/* This will serve as the profile for any   */
/* connection using the DSCH.               */
typedef struct UmtsT_Dsch_Connection_Profile
	{
	int      ptmsi;				    /* This sotres the PTMSI of the UE using this connection.       */
	int      qos;					/* This stores the qos class of the connection.                 */
	double   chnl_data_rate;		/* This stores the data rate for this connection of the DSCH 	*/
									/*   after rate matching.										*/
	Evhandle Tinactivity_evh;		/* This stores the inactivity timer for this connection.        */
	double   Tinactivity_start;		/* Store the inactivity timer start time.                       */
	} UmtsT_Dsch_Connection_Profile;

/* This serves as the profile for the DSCH  */
/* that the RNC will maintain to tract and  */
/* monitor its activity so that it can      */
/* perform DSCH admission control.          */
typedef struct UmtsT_Dsch_Capacity_Profile
	{
	double                         chnl_data_rate;				/* Store the cumulative data rate of the DSCH after rate match.	*/
	double						   max_chnl_data_rate;			/* Store the maxiumum capacity that the DSCH can support.		*/
	int							   number_of_connections;		/* Store the number of connections the DSCH supports.			*/
	Boolean                        cp_used[UMTSC_MAX_DSCH_CONN];/* Store whether an active RAB uses an index of the 'cp' array. */
	UmtsT_Dsch_Connection_Profile* cp [UMTSC_MAX_DSCH_CONN];	/* Store the array of profiles maintainted to represent active	*/
																/* connections running over the DSCH.							*/
	} UmtsT_Dsch_Capacity_Profile;

/* This structure will provide overhead		*/
/* information that the models will use to	*/
/* transmit and route packets.  This will	*/
/* belong to a packet format as a field		*/
/* size of 0 and of type structure.			*/
typedef struct UmtsT_Packet_Information
	{
	int dest_imsi;												/* This serves as a unique number to identify a UE.				*/
	int	qos;													/* This indicates the QoS class of the packet.					*/
	UmtsT_Logical_Ch_Info*	logical_ch_ptr;						/* This indicates the logical channel of the packet:			*/
																/*  source in the uplink, dest in the downlink					*/
	} UmtsT_Packet_Information;

/* SGSN message to GGSN.					*/	
typedef struct 
	{
	IpT_Address		ue_addr;									/* This serves as a unique number to identify a UE.				*/
	int				qos;										/* This indicates the QoS class of the packet.					*/
	} UmtsT_Sgns_Gsgn_Info;

/* This will store the associated logical	 */
/* channel pool information along with the	 */
/* tranport channel queue (for RNC downlink).*/
typedef struct UmtsT_Logical_to_Transport_Tx_Buffer
	{
	OmsT_Buffer_Handle			transport_tx_buffer_hdl;

	UmtsT_Logical_Channel_Pool	logical_tx_buffer_pool;
	Boolean						logical_pool_initialized;
	} UmtsT_Logical_to_Transport_Tx_Buffer;

/* This will store the information relevant	*/
/* to a common or shared channel connection.*/
typedef struct UmtsT_Common_Shared_Chnl_Conn
	{
	int					ptmsi;
    int					qos;
    double				chnl_data_rate;
    double				u_chnl_data_rate;  
	int                 rab_id;

    Evhandle			timer_inactivity_evh;
    double				timer_inactivity_start;

	Evhandle			timer_discard_evh;
	double				timer_discard_start;

	UmtsT_Logical_to_Transport_Tx_Buffer*	tx_buffer_map_hdl;
	OmsT_Buffer_Handle	retx_buffer_hdl;
	OmsT_Buffer_Handle	rcvd_buffer_hdl;	

	Sbhandle			seg_buffer_hdl;
	Sbhandle			rsm_buffer_hdl;		

	UmtsT_Rlc_Profile*	rlc_profile_ptr;

	int 				release_attempts_count;
	
	} UmtsT_Common_Shared_Chnl_Conn;

/* This serves as a channel profile for		*/
/* common and shared channels.  We'll use	*/
/* it to monitory activity and perform		*/
/* admission control.						*/
typedef struct UmtsT_Common_Shared_Chnl_Profile
	{
	double                          chnl_data_rate;
	double                          u_chnl_data_rate;					
    double                          max_chnl_data_rate;
    double                          u_max_chnl_data_rate;				
    int                             number_of_connections;
    int                             max_number_of_connections;
    Boolean*                        conn_used;
	UmtsT_Common_Shared_Chnl_Conn** conn;
	int*							buffer_status_array [UMTSC_NUM_QOS_CLASSES];
	int								buffer_status_array_size [UMTSC_NUM_QOS_CLASSES];
	int								buffer_status_array_index [UMTSC_NUM_QOS_CLASSES];
	double							send_count [UMTSC_NUM_QOS_CLASSES];
	double							send_count_increment [UMTSC_NUM_QOS_CLASSES];
	} UmtsT_Common_Shared_Chnl_Profile;

/* This will maintain the fields of a MAC	*/
/* packet that vary between the transport	*/
/* channels used in a UMTS network.			*/
typedef struct UmtsT_Mac_Pdu_Header_Fields
	{
	int tctf;	/* This stores the trasnport channel type.								*/
	int type;	/* This stores the UE ID type.											*/
	int ue_id;	/* This stores the UE ID of the destination UE.							*/
	int qos;	/* This stores the QoS of the data SDU encapsulated in the MAC packet.	*/
	} UmtsT_Mac_Pdu_Header_Fields;

/* The following are data structures that will be used if the dummy packet method for	*/
/* initial UE cell selection is used.													*/

/* The following array will be used for storing the product of downlink pathhloss and	*/
/* Node B transmitter gain. It will be used only if this particular way of initial cell	*/
/* selection is used.																	*/
extern double**	global_initial_downlink_params;

/* The following structure is used to store the antenna pattern table ID, phi and theta	*/
/* values of each Cell Controller's antenna.											*/
typedef struct UmtsT_Cell_Ctrl_Tx_Params
	{
	int		tx_objid;
	void*	antenna_pattern_tbl_id;
	double	ref_phi;
	double	ref_theta;
	double	bore_phi;
	double 	bore_theta;
	} UmtsT_Cell_Ctrl_Tx_Params;

/* The following structure is used to store the environment type and number of floors	*/
/* values of each Cell Controller's receiver.											*/
typedef struct UmtsT_Cell_Ctrl_Rx_Params
	{
	int		rx_objid;
	int		env_type;
	int	 	nb_floors;
	double	sigma;
	} UmtsT_Cell_Ctrl_Rx_Params;

/* Structure to store the relation between a cell's id index and its tx and rx object id*/
typedef struct UmtsT_Cell_IDTXRX_Map
	{
	int		cellid_index;
	Objid	tx_objid;
	Objid	rx_objid;
	} UmtsT_Cell_IDTXRX_Map;

/* Structure to retrieve the cell ID index when given the object ID of the receiver		*/
/* module serving that cell. This applies to Node Bs only.								*/
typedef struct UmtsT_RxObjid_CellIDIndex_Map
	{
	Objid	rx_objid;
	int		cellid_index;
	} UmtsT_RxObjid_CellIDIndex_Map;

/* Mappings that will be used to store the cell controllers' attributes.				*/
extern PrgT_Mapping_Handle	global_cell_ctrl_tx_params;
extern PrgT_Mapping_Handle	global_cell_ctrl_rx_params;
extern PrgT_Mapping_Handle global_cell_idtxrx_mapping;
extern PrgT_Mapping_Handle global_rxobjid_cellidindex_mapping;

/* Structure to store packets and enable checking of softer hand-over when the RNC		*/
/* sends L1 PDUs to the UE. This structure is used in function 							*/
/* umts_rnc_physical_layer_send ().														*/
typedef struct UmtsT_SofterHO_Jumbo_Pkt_Struct
	{
	int		node_b_index;
	int		output_strm;
	int		cellid_index;
	Packet*	L1_pdu_ptr;
	} UmtsT_SofterHO_Jumbo_Pkt_Struct;

/* Enumerated field to be used to mark L1 PDUs as duplicates or not. This will be used	*/
/* on the uplink by the UE's rlc_mac and by the Node B MUx.								*/
typedef enum UmtsT_L1PDU_Duplicate
	{
	UmtsC_Duplicate = 1,
	UmtsC_NotDuplicate
	} UmtsT_L1PDU_Duplicate;

/* Definitions used by PDCP header compression.											*/

/* Constants to identyfy the type of UMTS models.										*/
typedef enum
	{
	UmtsC_Pdcp_No_Compression, 				/* No compression is used.                   */
	UmtsC_Pdcp_Ip_Traffic_Compression,      /* For use with UMTS/IP models. 		     */ 
	UmtsC_Pdcp_Generic_Traffic_Compression  /* For use with UMTS/station models (non-IP).*/ 
	} UmtsC_Compression_Mode;

/* Structure used to store the PDCP header compression configuration.					*/
typedef struct
    {
    UmtsC_Compression_Mode	mode;					 		/* UMTS models type.	*/
	OmsT_Dist_Handle		udp_ip_comp_ratio_dist_handle;  /* Handler to the PDF use to generate the compression ratio. */
	OmsT_Dist_Handle		tcp_ip_comp_ratio_dist_handle;  /* Handler to the PDF use to generate the compression ratio. */	
    } UmtsC_Pdcp_Compression_Info;


/* Structs and global variables used to support UMTS Repeater. 							*/

/* Constants to identify type of link used between repeater and donor Node-B.			*/
typedef enum
	{
	UmtsC_Repeater_Conn_Air = 0,		/* Directional radio link						*/
	UmtsC_Repeater_Conn_Fiber			/* optical fiber link							*/
	} UmtsC_Repeater_Conn_Type;

/* Structure used to store all globally-relevant repeater information.					*/
typedef struct
	{
	int 						repeater_index;
	Objid						repeater_node_objid;
	Objid						repeater_mod_objid;
	Objid						tx_mod_objid;
	Objid						tx_chn_cmpd_id;
	Objid						rx_mod_objid;
	Objid						rx_chn_cmpd_id;
	char						repeater_node_name [256];

	int							donor_nodeb_cell_id;
	int							donor_nodeb_cell_index;
	UmtsC_Repeater_Conn_Type	donor_nodeb_connection_type;
	double						antenna_gain_with_donor;

	double						uplink_gain;
	double						uplink_gain_raw;
	double						downlink_gain;
	double						downlink_gain_raw;
	double						max_uplink_power;
	double						max_downlink_power;

	double						noise_figure;

	/* Repeater path loss information.								*/
    double  					sigma;
    int     					env_type;
    int     					nb_floors;

	/* Repeater antenna information.								*/
	void*  						antenna_model_id;
	double						pointing_ref_phi;
	double						pointing_ref_theta;
    double 						boresight_phi;	
    double 						boresight_theta;	
	
	/* The power scale factor is a fraction from 0 to 1 that 		*/
	/* indicates how much the transmit power of any given			*/
	/* transmission leaving the repeater needs to be scaled down	*/
	/* in order for the aggregate of all transmissions to be below	*/
	/* the max transmit power of the repeater.						*/
	/* The power scale factor is multiplied by the initial power	*/
	/* (produced by applying gain to received power) to yield the	*/
	/* appropriate "throttled" power (see power pipeline stages).	*/
	/* Updated by repeater process model when a packet is received.	*/
	double						last_uplink_power_scale_factor;
	double						last_downlink_power_scale_factor;
	
	/* Caches of repeater power information.  Used to calculate		*/
	/* interference effects of repeater.							*/
	/* Updated by repeater process model when a packet is received.	*/
	double						last_uplink_power_update_time;
	double						total_uplink_rcvd_power;
	double						total_uplink_tx_power;
	double*						total_uplink_rcvd_power_per_ue;
	double*						total_uplink_tx_power_per_ue;
	double						last_downlink_power_update_time;
	double						total_downlink_rcvd_power;
	double						total_downlink_tx_power;
	} UmtsT_Repeater_Info;

/* Repeater Information 		*/
extern int 						global_repeater_count;

extern UmtsT_Repeater_Info*		global_repeater_info;	/* indexed by repeater 				*/

/* Repeater to Node-B Mapping 	*/
/*  Structure used to store indices of repeaters that have a given cell as donor cell.	*/
typedef struct
	{
	int		num_associated_repeaters;		/* size of the following array	*/
	int*	associated_repeater_indices;
	} UmtsT_Associated_Repeaters;

/*  Array (indexed by Node-B cell index) of lists of repeaters associated with			*/
/*  each Node-B cell.																	*/
extern UmtsT_Associated_Repeaters*	global_repeaters_per_nodeb_cell;

/* Structure attached to downlink packet from Node-B to repeater.*/
/* Specifies how repeater is supposed to send packet.			 */
/* Attached to packet delivery event using op_ev_state_install().*/
typedef struct
	{
	int		channel;	/* channel index to deliver to			*/
	int		stream;		/* stream index to send to				*/
	Boolean	do_deliver;	/* specifies "deliver" or "send" 		*/
	double	tx_delay;	/* transmission delay					*/
	} UmtsT_Downlink_Tx_Specs;

/* Connection Information		*/
/* Stores propagation delay and pathloss for each link in downlink and uplink			*/
extern Global_Connection* 			global_repeater_to_ue_connection;
extern Global_Connection*			global_ue_to_repeater_connection;
extern Global_Connection*			global_repeater_to_nodeb_connection;
extern Global_Connection*			global_nodeb_to_repeater_connection;

/* Gain Information				*/
/* Stores tagain and ragain for each link in downlink and uplink						*/
extern Global_Gain*					global_repeater_to_ue_gain;
extern Global_Gain*					global_ue_to_repeater_gain;
extern Global_Gain*					global_repeater_to_nodeb_gain;
extern Global_Gain*					global_nodeb_to_repeater_gain;


/* Handling Duplicate Packets (caused by repeaters)			*/
/*  Structure used to hold statistic values and handles		*/
/*  for stats that need only one value per unique packet.	*/
/*  The value(s) can be written to the matching stat(s)		*/
/*  when a duplicate packet info struct is overwritten.		*/
typedef struct
	{
	/* Record only the MAX actual Eb/No received for this UE.*/
	double		max_actual_ebno;
	Stathandle	max_actual_ebno_stathndl;
	
	/* Record only the MIN target Eb/No set for this UE.	*/
	double		min_target_ebno;
	Stathandle	min_target_ebno_stathndl;
	} UmtsT_Duplicate_Packet_Stats;

/*  Structure used to store whether or not a particular		*/
/*  packet has been successfully received at a given rcvr.	*/
typedef struct
	{
	int				spread_code;	/* Taken from chnlid_ptr: should be different for packets from different cells	*/
	int				cell_index;		/* Inferred from spread_code.													*/

	OpT_Packet_Id	pk_tree_id;		/* ID shared by all copies of a given packet									*/
	int				current_bin;	/* Taken from chnlid_ptr: should be the same for duplicate packets				*/

	double			interference;	/* Cache for interference, so duplicates don't need to recalculate				*/
	
	Boolean			was_successful;	/* Was the packet received without errors? 										*/
	
	UmtsT_Duplicate_Packet_Stats	stats_info;
	} UmtsT_Duplicate_Packet_Info;

/*  Structure used to store array of duplicate packet info	*/
/*  for multiple packets for a given receiver.				*/
/*  Use List of UmtsT_Duplicate_Packet_Info structs, since	*/
/*  during soft handover there can be packets from different*/
/*  Node-Bs with the same base spread code (code % #_CODES).*/
typedef struct
	{
	List*			duplicate_pk_array [UMTSC_NUM_SPREAD_CODES];	/* array of lists of UmtsT_Duplicate_Packet_Info structs	*/
	} UmtsT_Duplicate_Packets_Log;

/* Arrays (indexed by UE index and Node-B cell index, respectively)	*/
/* of duplicate packet logs.  Used to determine if an instance of	*/
/* a given packet should be discarded or forwarded up the protocol	*/
/* stack.  Also used for power control calculations to keep track	*/
/* of whether or not the calculation has already been done.			*/
extern UmtsT_Duplicate_Packets_Log*	global_ue_duplicate_pks_logs;	/* indexed by UE */
extern UmtsT_Duplicate_Packets_Log*	global_nodeb_duplicate_pks_logs;/* indexed by cell */

extern Boolean Global_Duplicate_Packet_Initializations_done;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif		/* _UMTS_H_INCLUDED_ */
