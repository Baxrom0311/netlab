/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/wlan_support.h (24986 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** wlan_support.h				**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_WLAN_SUPPORT_H_INCLUDED_
#define _WLAN_SUPPORT_H_INCLUDED_


/** Include directives.		**/
#include <opnet.h>
#include <oms_bgutil.h> 
#include <oms_tan.h>
#include <oms_rr.h>
#include <oms_pr.h>  
#include <prg_bin_hash.h>

#if defined (__cplusplus)
extern "C" {
#endif


/** Constants				**/

/* Number of EDCA access categories.								*/
#define	WLANC_HCF_AC_COUNT				4

/* Number of HCF traffic classes.									*/
#define WLANC_HCF_TC_COUNT				8

/* Packet lengths for control frames.								*/ 
#define WLANC_ACK_LENGTH				112 		/* bits */
#define WLANC_CTS_LENGTH				112			/* bits */
#define WLANC_RTS_LENGTH				160			/* bits */
#define WLANC_BAR_LENGTH				192			/* bits */
#define WLANC_BA_LENGTH					1216		/* bits */

/* Maximum data bits in MAC service data unit received from higher	*/
/* layer.															*/ 
#define WLANC_MAXMSDU_LENGTH			18432		/* bits */ 
 
/* Total size of MAC frame headers and the FCS fields in bits for	*/
/* the QoS and non-QoS data	frames that do not use the "Address 4"	*/
/* field.															*/
#define WLANC_MPDU_HEADER_SIZE			224			/* bits	*/
#define	WLANC_QOS_MPDU_HEADER_SIZE		240			/* bits */

/* The size of SERVICE and Tail fields in the OFDM PLCP headers.	*/
#define	WLANC_SERVICE_AND_TAIL_SIZE		22			/* bits */

/* The minimum PLCP overhead in bits (infra-red PHY using 1 Mbps),	*/
/* which is already included in the WLAN packet formats.			*/							
#define WLANC_DEFAULT_PLCP_OVERHEAD		57			/* bits */

/* Sequence control consists of 12-bit sequence number and 4-bit	*/
/* fragment number.													*/
#define	WLANC_SEQ_NUM_SIZE				12			/* bits */
#define	WLANC_FRAG_NUM_SIZE				4			/* bits */
#define WLANC_FRAG_NUM_BIT_MASK			0x000F
#define	WLANC_SEQ_CNTL_INIT_VALUE		0xFFFF

/* The wrap-around value for the sequence numbers of the WLAN		*/
/* frames, which is 2^12, since seqeunce number is 12 bits.			*/
#define	WLANC_SEQ_NUM_WRAP_VALUE		4096

/* The size of status bitmap in block ACK messages.					*/
#define	WLANC_BA_STATUS_BITMAP_SIZE		128 		/* bytes; must be a multiple of 2 bytes (16 bits)	*/

/* Number of maximum MSDUs that can be ACKed in a block-ACK.		*/
#define	WLANC_BA_STATUS_BITMAP_MAX_MSDU	(WLANC_BA_STATUS_BITMAP_SIZE * 8 / (WLANC_SEQ_NUM_SIZE + WLANC_FRAG_NUM_SIZE))

/* Size of the BA status bitmap kept at the recipient.				*/
#define	WLANC_BA_RECIPIENT_SB_MAX_MSDU	(3 * WLANC_BA_STATUS_BITMAP_MAX_MSDU)

/* Number of operational WLAN channels.								*/
#define	WLANC_11a_OPER_CHNL_COUNT		12
#define	WLANC_11b_OPER_CHNL_COUNT		11

/* Physical layer standard specific parameters.						*/
#define WLANC_11a_CHNL_BANDWIDTH		20.0		/* MHz	*/
#define	WLANC_11b_CHNL_BANDWIDTH		22.0		/* MHz	*/
#define	WLANC_11a_FIRST_CHNL_MIN_FREQ	5170.0		/* MHz	*/
#define	WLANC_11b_FIRST_CHNL_MIN_FREQ	2401.0		/* MHz	*/
#define	WLANC_11b_LAST_CHNL_MAX_FREQ	2473.0		/* MHz	*/
#define	WLANC_11a_CHNL_SPACING			20.0		/* MHz	*/
#define	WLANC_11b_CHNL_SPACING			5.0			/* MHz	*/
#define	WLANC_11a_MIN_MANDATORY_DRATE	6000000.0	/* bps	*/
#define	WLANC_11b_MIN_MANDATORY_DRATE	1000000.0	/* bps	*/
#define	WLANC_11b_CHIP_RATE				11000000.0	/* cps	*/

/* PLCP overheads based on physical layer technology.				*/
#define	WLANC_PLCP_OVERHEAD_FHSS		128E-06		/* sec	*/
#define	WLANC_PLCP_OVERHEAD_DSSS_LONG	192E-06		/* sec	*/
#define	WLANC_PLCP_OVERHEAD_DSSS_SHORT	 96E-06		/* sec	*/
#define	WLANC_PLCP_OVERHEAD_IR_1MBPS	 57E-06		/* sec	*/
#define	WLANC_PLCP_OVERHEAD_IR_2MBPS	 45E-06		/* sec	*/
#define	WLANC_PLCP_OVERHEAD_OFDM		 20E-06		/* sec	*/

/* Sizes of beacon frame body components.							*/
#define	WLANC_BC_COMP_DS_PS_SIZE		24	/* bits	*/
#define	WLANC_BC_COMP_FH_PS_SIZE		56	/* bits	*/
#define	WLANC_BC_COMP_CF_PS_SIZE		64	/* bits	*/
#define	WLANC_BC_COMP_EDCA_PS_SIZE		160	/* bits	*/
#define	WLANC_BC_COMP_SUP_RATE_SIZE		8	/* bits	*/
#define	WLANC_BC_COMP_EXT_RATES_SIZE	16	/* bits	*/
#define	WLANC_BC_COMP_ERP_INFO_SIZE		24	/* bits	*/

/* Sizes of various action management frame bodies.					*/
#define	WLANC_ACT_MGMT_ADDBA_SIZE		72	/* bits */
#define	WLANC_ACT_MGMT_DELBA_SIZE		48	/* bits */

/* Size of certain action frame components used in bit operations.	*/
#define WLANC_MMPDU_ACTION_FD_SIZE		8	/* bits */
#define WLANC_MMPDU_TID_FD_SIZE			4	/* bits */
#define WLANC_MMPDU_TID_BIT_MASK		0x0F

/* Signal (length) extension that follows 802.11g transmissions		*/
/* using ERP-OFDM mode.												*/
#define	WLANC_11g_SIGNAL_EXTENSION		6E-06		/* sec	*/

/* A small delay (= 10 nsec) between the transmission and reception	*/
/* of a CTS-to-self message to guarantee that the packet isn't		*/
/* delivered before the transmitter completes the transmission.		*/
#define	WLANC_CTS_TO_SELF_RX_DELAY		0.00000001

/* UP (User Priority) value assigned to the data frames received by	*/
/* QSTAs from legacy STAs.											*/
#define	WLANC_nQSTA_DATA_UP				0

/* Reliability related constants.									*/
#define	WLANC_AP_RELIABLE				1.0
#define	WLANC_AP_UNRELIABLE				0.0
#define	WLANC_AP_RELIABILITY_UNKNOWN 	-1.0
#define	WLANC_AP_SCAN_START_THRESHOLD	0.5
#define WLANC_AP_RELIABILITY_COEFF		0.8
#define	WLANC_AP_UNCONNECTED			-1

/* In the idle state, number of beacon intervals after which the	*/
/* STA will wake up to check if it is still connected, if scanning	*/
/* is based on beacon reliability. There are no interrupts pending	*/
/* in the idle state, therefore, it is possible that the STA's		*/
/* state may be set to "scan" from a pipeline state without the MAC	*/
/* becoming aware of the state change till a packet	arrives from	*/
/* the higher layer. Hence, there is a need to schedule periodic	*/
/* interrupts when in IDLE.    										*/
#define WLANC_CONN_CHK_BEACON_MULT		5.0  

/* Period after which the STA will check for connectivity if		*/
/* scanning is distance based. 										*/
#define WLANC_CONN_CHK_DIST_INTERVAL	10.0

/* When in the SCAN state, the period that an STA will wait before	*/
/* trying a new	channel. 											*/
#define WLANC_NEW_SCAN_BEACON_MULT		2.5

/* Special value indicating BSS identification is not used.			*/
#define	WLANC_BSSID_NOT_USED			-1

/* Special value indicating BSS identification is currently unset.	*/
#define WLANC_BSS_ID_UNKNOWN			-2

/* Special value indicating radio transceiver frequencies are set	*/
/* based on the BSS identification.									*/
#define WLANC_BSS_BASED_FREQ_USED		-1.0

/* Special value indicating that the bandwidth of the transceiver	*/
/* channels are configured to use the standard value of the			*/
/* specified physical layer technology.								*/
#define	WLANC_PHY_BASED_BW_USED			-1.0

/* Special value indicating that WLAN beacon transmission			*/
/* efficiency mode is disabled.										*/
#define	WLANC_PERIODIC_BEACON_TX		-1

/* Constants used in customized WLAN pipeline stage models.			*/
#define	WLANC_NEIGHBOR_BSS_PKT_REJECT	-1

/* Speed of light (m/s). 											*/
#define C								3.0E+08		

/* 16 times pi-squared. 											*/
#define SIXTEEN_PI_SQ					(16.0 * VOSC_NA_PI * VOSC_NA_PI)	

/* A large, random, 4-byte integer ID to identify the radio			*/
/* receiver channels as WLAN receiver channels before accessing		*/
/* their state information.											*/
#define	WLANC_RXCH_STATE_ID				0x46FA62A7

/* Bit masks to identify specific sets of WLAN frame types.			*/
#define	WLANC_ACK_BIT					0x01
#define	WLANC_POLL_BIT					0x02
#define	WLANC_NULL_DATA_BIT				0x04
#define	WLANC_QOS_DATA_BIT				0x08
#define	WLANC_CONTROL_TYPE_BIT			0x10
#define	WLANC_DATA_TYPE_BIT				0x20

/* Bit coding used in constructing the interrupt code for the		*/
/* process interrupts in order for the STAs to inform the QAP		*/
/* regarding their association or deassociation with their			*/
/* capability information.											*/
#define	WLANC_ASSOCIATION_BIT			0x01 /* Not set in case of deassociation.*/
#define	WLANC_QOS_SUPPORT_BIT			0x02
#define	WLANC_ERP_SUPPORT_BIT			0x04
#define	WLANC_BA_SUPPORT_BIT			0x08
#define WLANC_ADDRESS_BIT_SHIFT			4	 /* i.e., number of special bits.	 */


/** Macros Definitions		**/

/* When virtual scanning is used, two different thresholds are used to	*/
/* decide when the STA must start looking for a new AP, and when a new	*/
/* AP is considered acceptable. This brings in a "hysteresis" which		*/
/* ensures that the STA does not flip-flop rapidly between APs.			*/
#define WLANC_ROAM_SCAN_START_VIRTUAL_THRESH(rx_pow_thrshld)	(1.0 * rx_pow_thrshld)
#define WLANC_ROAM_NEW_CONN_VIRTUAL_THRESH(rx_pow_thrshld)		(1.1 * rx_pow_thrshld)

/* Macro definition for string handling.                           		*/
#define PKPRINT_STRING_INSERT(str, contents, list)                              \
	{                                                                           \
	str = (char*) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));   \
	strcpy (str, contents);                                                     \
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);                           \
	}


/** Enumarated Types		**/

/* Define an enumarated type for the the modeled wireless LAN frame		*/
/* types. Assign an hexadecimal value to represent the 2-bit type and	*/
/* 4-bit subtype information as specified in section 7.1.3.1.2 of IEEE	*/
/* 802.11 standard. Use the last two bits of the first 4 bits for type,	*/
/* and last 4 bits for subtype information (i.e., use the bit order/	*/
/* values "0 0 b3 b2 b7 b6 b5 b4" for the hexadecimal number, where 	*/
/* b2,...,b7 are the bit values listed in section 7.1.3.1.2).			*/
typedef enum WlanT_Mac_Frame_Type
	{
	WlanC_Beac		= 0x08, /* Beacon management frame					 */
	WlanC_Action	= 0x0D,	/* Action management frame					 */
	WlanC_BAR		= 0x18,	/* Block ACK Request control frame			 */
	WlanC_BA		= 0x19,	/* Block ACK control frame					 */	
	WlanC_Rts 	 	= 0x1B, /* RTS code set into the RTS control frame	 */
    WlanC_Cts  		= 0x1C, /* CTS code set into the CTS control frame	 */
	WlanC_Ack  		= 0x1D, /* ACK code set into the ACK control frame	 */
	WlanC_Cf_End 	= 0x1E,	/* Frame indicates the end of CFP during PCF */
	WlanC_Cf_End_A 	= 0x1F, /* A CFP end frame with a piggybacked ACK	 */
 	WlanC_Data 		= 0x20, /* Data code set into the Data frame      	 */
	WlanC_Data_Ack	= 0x21,	/* A data frame with a piggybacked ACK sent	 */
							/* in CFP									 */
	WlanC_Data_Poll	= 0x22, /* Send data from AP when the addressed STA	 */
							/* is permitted to transmit during the PCF   */
	WlanC_Data_A_P	= 0x23, /* Data + CF-Ack + CF-Poll frame			 */
	WlanC_Data_Null	= 0x24,	/* If the station has been polled and no ACK */
							/* or data pending to be sent, Data_Null	 */
							/* will be transmitted						 */
	WlanC_Cf_Ack 	= 0x25,	/* If a pending ACK needs to be transmitted	 */
	WlanC_Cf_Poll 	= 0x26,	/* CFP poll frame							 */
	WlanC_Cf_A_P 	= 0x27,	/* CF-Ack + CF-Poll (no data) frame			 */
	WlanC_QoS_Data	= 0x28,	/* Data frame sent by 11e capable STAs		 */
	WlanC_None 		= 0xFF  /* Special value for unset frame type info	 */
	} WlanT_Mac_Frame_Type;

/* Defining codes for the physical layer characteristics type.			*/
typedef enum WlanT_Phy_Char_Code
	{
	WlanC_Frequency_Hopping,			
	WlanC_Direct_Sequence,				
	WlanC_Infra_Red,
	WlanC_OFDM_11a,
	WlanC_ERP_OFDM_11g
	} WlanT_Phy_Char_Code;

/* Physical layer technology types based on the corresponding standard.	*/
typedef enum WlanT_Phy_Type
	{
	WlanC_11a_PHY,
	WlanC_11b_PHY,
	WlanC_11g_PHY
	} WlanT_Phy_Type;

/* Different types of WLAN MACs based on supported functionality.		*/
typedef enum WlanT_MAC_Type
	{
	WlanC_nAP_STA,
	WlanC_AP,
	WlanC_nAP_QSTA,
	WlanC_QAP
	} WlanT_MAC_Type;

/* Multiple scan types are available for roaming.						*/
typedef enum
	{
	WlanC_Scan_Type_Beacon,
	WlanC_Scan_Type_Distance
	} WlanC_Scan_Type;

/* Define the three possible values that a global variable takes to		*/
/* check and ensure that all the MAC modules are either BSS ID based or	*/
/* purely subnet based. The variable is initialized to Not_Set and the	*/
/* first wireless MAC process sets it to either	Entire_Subnet (if		*/
/* BSS_Identifier is Not Used) or Bssid_Subnet (if the BSS_Identifier	*/
/* is set to some value other than Not Used).							*/						  
typedef enum WlanT_Bssid_Approach
	{
	WlanC_Not_Set,				/* Type of network not set				*/
	WlanC_Entire_Subnet,		/* The network is a pure subnet			*/
	WlanC_Bss_Divided_Subnet	/* The network is a BSS based subnet	*/
	} WlanT_Bss_Identification_Approach;
 
/* Category field values of action MMPDUs.								*/
typedef enum WlanT_Act_Mgmt_Category
	{
	WlanC_Category_QoS         = 0x01,
	WlanC_Category_Direct_Link = 0x02,	
	WlanC_Category_Block_ACK   = 0x03
	} WlanT_Act_Mgmt_Category;

/* Action field values of action MMPDUs.								*/
typedef enum WlanT_Act_Mgmt_Action
	{
	WlanC_Action_ADDBA_Request  = 0x00,
	WlanC_Action_ADDBA_Response = 0x01,
	WlanC_Action_DELBA          = 0x02,
	WlanC_Action_Bit_Map        = 0xFF
	} WlanT_Act_Mgmt_Action;

/** Structure Definitions	**/

/* Data structure used within WLAN Header field of	*/
/* the WLAN Data packets.							*/ 
typedef struct
    {
	int			more_frag;
	Boolean		retry;				/* Set for the frames retransmitted on the physical medium.		*/
	int			order;
	int			tods;
	int			fromds;
	double		duration;  			/* Duration for which the channel is contended for. Network		*/
						   			/* Allocation Vector per the IEEE802.11 standard.				*/
	OpT_Int64	address1; 			/* Destination Address of the final recipient(s) of the frame.	*/
	OpT_Int64	address2; 			/* Source Address from where the frame is originated.			*/
	OpT_Int64	address3; 			/* Receiver Address that identifies the immediated recipient	*/
						   			/* station(s) address.											*/
	int			sequence_control; 	/* Seq control field containing sequence and fragments nums.	*/
	OpT_Int64	address4; 			/* Transmitter Address of the station that has last transmitted	*/
									/* the frame.													*/
	int			more_data;			/* If set, indicates STA has additional packets to send.		*/
									/* Currently only implemented for PCF.							*/
	int			hl_protocol;		/* Protocol information of encapsulated higher layer data		*/
									/* (doesn't exist in actual header, added for simulation		*/
									/* purposes only).												*/
    } WlanT_Data_Header_Fields;

/* Data structure for header fields of the			*/  
/* wireless_lan control (RTS, CTS, ACK) packets. 	*/
typedef struct
    {
	int			retry;				/* Set in the ACKs of the data frames received as duplicates.	*/
	double		duration;  			/* Duration for which the channel is contended for. Network		*/
						   			/* Allocation Vector per the IEEE802.11 standard.				*/
	OpT_Int64	rx_addr; 			/* Destination Address of the final recipient(s) of the frame.	*/
	OpT_Int64	tx_addr; 			/* Source Address from where the frame is originated.			*/
    } WlanT_Control_Header_Fields;

/* For PCF support, Contention Free Parameters		*/
/* structure.										*/
typedef struct
	{
	int			cfp_count;			/* Indicates the number of beacon frames remaining till the		*/
									/* next CFP.													*/
									/* If this value is set to 0, indicates the start of CFP.		*/
	int			cfp_period;			/* Number of beacons to be sent between the CFPs.				*/
	double		cfp_maxduration;	/* Maximum allowed length of CFP in seconds. 					*/
	double		cfp_durremaining;	/* Time in seconds remaining in the current CFP period.			*/
	} WlanT_CF_Parameters;

/* EDCA parameter record structure for an access	*/
/* category.										*/
typedef struct
	{
	int			aifsn;
	int			cwmin;
	int			cwmax;
	int			txop_limit;
	} WlanT_AC_EDCA_Param_Rec;

/* Beacon body structure.							*/
typedef struct
	{
	double 					timestamp;		/* Actual tx time of the beacon frames in seconds.		*/
	double					beacon_intv;	/* Time interval between target beacon transmit times.	*/
	WlanT_CF_Parameters		cf_par;			/* PCF Parameters.										*/
	Boolean					non_erp_present;/* "Non ERP Present" field of ERP information element	*/
											/* specified in 802.11g standard.						*/
	WlanT_AC_EDCA_Param_Rec* edca_param_set_arr;	/* EDCA parameters for each access category		*/
											/* advertised by QAP for its QSTAs.						*/
	} WlanT_Beacon_Body_Fields;

/* Record to store information related to roaming.	*/
typedef struct 
	{
	PrgT_Mutex*		roam_info_mutex;/* Mutex to serialize accessing the roam state information		*/
									/* between the MAC and the power pipeline stage.				*/
	Boolean			enable_roaming;	/* Roaming may be disabled based on this flag.					*/
	Boolean 		scan_mode;		/* Mode that indicates that the STA is scanning for a new AP .	*/
									/* The STA will switch channels, stop transmitting until a new	*/
									/* AP is found.													*/
	WlanC_Scan_Type	scan_type;		/* We can either use beacon reception or distance to find the	*/
									/* best AP to connect to.										*/
	int				current_bss_id;	/* BSS ID for scanning purpose. 								*/
	Objid			last_accepted_ap_ch_objid;	
	double 			ap_reliability; /* Indicator that stores the reliability of the current AP.		*/	
	double			lat;			/* Position cached for distance based roaming. 					*/
	double  		lon;
	double  		alt;
	} WlanT_Roam_State_Info; 


/* Receiver channel state information.				*/
typedef struct
	{
	int						state_info_id;		/* Number to identify WLAN rx channel state info.	*/
    Boolean                 busy_due_to_jammer; /* Set this flag if the receive will be set to busy */
                                                /* because of a incomming valid jammer frame.       */
	Objid					mac_strm_objid;		/* Obj ID of the packet stream from receiver to	MAC.*/
	WlanT_Phy_Type			phy_tech;			/* WLAN Standard/PHY tech that receiver supports.	*/
	WlanT_Roam_State_Info*	roaming_info_ptr;	/* Roaming related information.						*/
	double					rx_power_thresh;	/* Power threshold for accepting received frames.	*/
	double					rx_end_time;		/* Reception end time of the last received frame.	*/
	double                  jammer_rx_end_time; /* Reception end time of the last jammer frame.     */
    double                  wlan_pk_rx_end_time;/* Reception end time of the last received WLAN     */
                                                /* frame. Jammer frame will not update this value.  */

	/* Variables used in congestion areas analysis. */
    double                          data_rate;
	char*			                port_name_ptr;
	char*			                node_name_ptr;
	Boolean                         congestion_area;
	OmsT_Bgutil_Routed_State*		routed_bgutil_state_ptr;	
	} WlanT_Rx_State_Info;

/* Information regarding the location of each AP.	*/
typedef struct WlanT_AP_Position_Info
	{
	struct WlanT_AP_Position_Info*	next_ptr;	/* Next one in the chain.							*/	
	int								ap_bss_id;
	int								ap_channel_num;
	double  						tx_power;
	double							lat;
	double  						lon;
	double  						alt;
	}
WlanT_AP_Position_Info;

/* Define a structure to maintain a copy of each	*/
/* unique data frame received by the station. This	*/
/* is done so that the station can discard any		*/
/* additional copies of the frame received by it. 	*/
typedef struct WlanT_Mac_Duplicate_Buffer_Entry
	{	
	int         tx_station_address;  /* store the station address of transmitting station	*/
	int 		sequence_id		  ;  /* rcvd packet sequence id 						 	*/	
	int		    fragment_number	  ;  /* rcvd packet fragment number                      	*/	 
	} WlanT_Mac_Duplicate_Buffer_Entry;

/* Information record for each BSS.					*/
typedef struct bss_mapping_info
	{
	int 					bss_idx;
	OpT_Int64				ap_sta_addr;
	Objid					ap_objid;
	WlanT_Phy_Char_Code		ap_phy_char;
	Boolean					ap_dist_edca_params;
	Prohandle				ap_prhndl;
	int						non_erp_sta_count;
	int						nqsta_count;
	Boolean					is_nqbss;
	Boolean					ap_block_ack_support;
	PrgT_Mapping_Handle 	sta_mapping_hndl;
	} WlanT_Bss_Mapping_Info;


/** Global Variables Declarations.	**/

/* Global linked list of AP position info.			*/
extern WlanT_AP_Position_Info* 			global_ap_pos_info_head;

/* Global variable to keep note of the nature of	*/
/* the subnet. This variable is initialized to not	*/
/* set.												*/
extern WlanT_Bss_Identification_Approach	bss_id_type;

/* Read-only array of the minimum frequencies of	*/
/* the 12 operational 802.11a WLAN channels.		*/
extern double	WLANC_11a_CHNL_MIN_FREQ_ARRAY [WLANC_11a_OPER_CHNL_COUNT];

/* Read-only arrays for mandatory 802.11a and		*/
/* 802.11g data rates.								*/
extern double	WLANC_11a_MANDATORY_DRATE_ARRAY [3];
extern double	WLANC_11g_MANDATORY_DRATE_ARRAY [7];

/* Indices of the fields of the data frame packet	*/
/* format "wlan_mac" to be used to get/set field	*/
/* values in a quicker way rather than using the	*/
/* field name.										*/
extern int		WLANC_DATA_TYPE_FD, WLANC_DATA_HEADER_FD, WLANC_DATA_QOS_FD, WLANC_DATA_BODY_FD;
extern int		WLANC_DATA_ACCEPT_FD, WLANC_DATA_PKID_FD;

/* Indices of the fields of the control frame		*/
/* packet format "wlan_control" to be used to		*/
/* get/set field values in a quicker way rather		*/
/* than using the field name.						*/
extern int		WLANC_CNTL_TYPE_FD, WLANC_CNTL_HEADER_FD, WLANC_CNTL_BA_FD, WLANC_CNTL_ACCEPT_FD;

/* Index of the beacon body field of the beacon		*/
/* frame.											*/
extern int		WLANC_BEACON_BODY_FD;

/* Indices of the fields of action management		*/
/* packet format "wlan_action_mmpdu_body".			*/
extern int		WLANC_ACT_MGMT_CAT_ACT_FD, WLANC_ACT_MGMT_TID_FD, WLANC_ACT_MGMT_PARAMS_FD;

/** Prototypes of the functions implemented in		**/
/** wlan_support external source model.				**/

void							wlan_pk_field_indices_initialize (void);
WlanT_Data_Header_Fields*		wlan_pk_dhstruct_create (void); 
WlanT_Control_Header_Fields*	wlan_pk_chstruct_create (void);
void*							wlan_pk_dhstruct_copy (void* pk_dh_ptr, unsigned int size); 
void*							wlan_pk_chstruct_copy (void* pk_ch_ptr, unsigned int size);
void  							wlan_pk_dhstruct_destroy (void* pk_dhstruct_ptr); 
void  							wlan_pk_chstruct_destroy (void* pk_chstruct_ptr);
void 							wlan_pk_data_header_pkprint (void* pk_dh_ptr, PrgT_List* output_list);
void 							wlan_pk_control_header_pkprint (void* pk_ch_ptr, PrgT_List* output_list);
WlanT_Beacon_Body_Fields*		wlan_pk_bbstruct_create (void);
void*							wlan_pk_bbstruct_copy (void* pk_bb_ptr, unsigned int size);
void 							wlan_pk_bbstruct_destroy (void* pk_bbstruct_ptr);
void 							wlan_pk_beacon_body_pkprint (void* pk_bb_ptr, Prg_List* output_list);
void							wlan_frame_type_conv (WlanT_Mac_Frame_Type frame_type, char* frame_type_name); 
int								wlan_bss_id_list_manage (int bssid, WlanT_Phy_Type bss_phy_type, const char* operation);
void							wlan_rxgroup_reduce (Objid txch_objid, WlanT_Phy_Char_Code txch_phy, WlanT_Roam_State_Info* mac_roam_info_ptr);
double							wlan_ctrl_response_drate_determine (double rcvd_data_rate);
void							wlan_frame_tx_phy_info_set (Packet* frame_ptr, double tx_data_rate, WlanT_Phy_Type phy_type, WlanT_Phy_Char_Code phy_tech);
void							wlan_rcvd_pkt_higher_layer_forward (Packet* pkptr, Boolean bridge_mac, Sbhandle mac_client_reasmbl_buf, int hl_strm);
double							wlan_min_freq_for_chan (int chan_num, WlanT_Phy_Type phy_type);
Boolean							wlan_11a_channel_is_regular (double frequency, int* channel_num_ptr);
void							wlan_set_transceiver_channel (int chan_num, WlanT_Phy_Type phy_type, Objid txch_objid, Objid rxch_objid);
void							wlan_support_congestion_area_info_update (Packet* tracer_pkptr, WlanT_Rx_State_Info* rx_state_ptr);
void							wlan_ap_position_publish (WlanT_AP_Position_Info* ap_pos_info_ptr);
void							wlan_ap_eval_virtual (Objid sta_node_objid, WlanT_Roam_State_Info* sta_roam_info_ptr, WlanT_AP_Position_Info* ap_pos_info_ptr, 
													  int channel_num, WlanT_Phy_Type phy_type, double rx_pow_threshold);
double 							wlan_ap_signal_strength_calc (double prop_distance, WlanT_AP_Position_Info *ap_info_ptr, 
															  int channel_num, WlanT_Phy_Type phy_type);
void 							wlan_ap_reliability_eval (Packet *beacon_pkptr, int accepted, WlanT_Roam_State_Info*);
PrgT_Mapping_Handle				wlan_bss_mapping_get (void);
WlanT_Bss_Mapping_Info*			wlan_bss_info_get (int bssid);
OpT_Int64 						wlan_get_ap_sta_addr (int bss_idx);
void							wlan_error_print (const char* msg1, const char* msg2, const char* msg3);

/* Callback functions		*/
void*							wlan_bss_info_get_key (void *value_ptr);
int 							wlan_mapping_int_key_compare (void *key_a_ptr, void *key_b_ptr);
void 							wlan_bss_info_free (void *value_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _WLAN_SUPPORT_H_INCLUDED_ */
