/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_atm_interfaces_v3.h (59164 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of atm/ams_support_v2.ex.c (component 8).
 */
/* ams_atm_interfaces_v3.h */ 
/* File that defines data structures and constants used		*/
/* for ATM layer interprocess communication conventions.	*/


/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <ams_interfaces_v2.h>
#include <ams_atm_rte_support.h>
#include <ams_atm_address_support.h>
#include <pnni_sig_support_dtypes.h>
#include <oms_qm.h>
#include <oms_bgutil.h>
#include <oms_dim_stat_support.h>
#include <prg_vector.h>


/* Protect against multiple includes. 	*/
#ifndef	_AMS_ATM_INTERFACES_V3_H_INCLUDED_
#define _AMS_ATM_INTERFACES_V3_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*			MACRO DEFINITIONS 			   */	
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/


/* Define a trace                          */
#define LTRACE_ATM_QOS (op_prg_odb_ltrace_active ("atm_qos"))


/* Macro for cost auto assignment							*/
#define AMSC_ATM_ADMIN_COST_AUTO_ASSIGN		0.0

/* Macro to identify dynamic bandwidth allocation	*/
#define	AMSC_DYNAMIC_BW_ALLOCATION			-1.0

/* Percentage of link bandwidth allocated to signalling		*/
#define	AMSC_ATM_SIGVC_PER_SIGNAL			10.0
#define	AMSC_ATM_SIGVC_PER_ROUTE			10.0

/* Symbolic constants for Signalling VP and VCs  The total Peak Cell Rate for the signalling	*/
/* VP is set in this example to twice the PCR requirements for the call signalling and 			*/
/* routing cells.  Usage Parameter Control (UPC) functions are not performed on signalling and	*/
/* routing cells.  The PCRs are specified for Call Admission Control functions.					*/
#define AMSC_ATM_SIGVC_PCR_SIGNAL			0.1			/* Percentage of the link bandwidth */
#define AMSC_ATM_SIGVC_PCR_ROUTE			0.1			/* Percentage of the link bandwidth	*/	
#define AMSC_ATM_SIGVP_PCR					(AMSC_ATM_SIGVC_PCR_SIGNAL + AMSC_ATM_SIGVC_PCR_ROUTE)
#define AMSC_ATM_SIGVP_VPI					0
#define AMSC_ATM_SIGVC_VCI_SIGNAL			5
#define AMSC_ATM_SIGVC_VCI_ROUTE			6
#define	AMSC_SIGNALLING_QUEUE				0
#define AMSC_DATA_QUEUE						1
#define AMSC_LOW_LATENCY_QUEUE				-1
#define AMSC_SIGNALLING_QUEUE_WEIGHT		17
#define AMSC_ATM_DEFAULT_VPI				0 /* VPI value for all SVCs 						*/

/* Macro to identify a data as belonging to the control plane */
#define AMSC_CONTROL_CHANNEL_DATA(vpi_value,vci_value) (vpi_value == AMSC_ATM_SIGVP_VPI && \
													   (vci_value == AMSC_ATM_SIGVC_VCI_SIGNAL || \
														vci_value == AMSC_ATM_SIGVC_VCI_ROUTE)) 

/* Symbolic constants for the payload type in an ATM cell.  AAL5 cells are organized into 		*/
/* frames.  The last cell of the frame is marked as the END FRAME.								*/
#define AMSC_ATM_PAYLOAD_TYPE_SIGNAL			   	0
#define AMSC_ATM_PAYLOAD_TYPE_DATA					1		             
#define AMSC_ATM_PAYLOAD_TYPE_DATA_SOP				9    /* Start Of Packet - 001001 binary */
#define AMSC_ATM_PAYLOAD_TYPE_DATA_COP				17   /* Continuation Of Packet - 010001 binary */
#define AMSC_ATM_PAYLOAD_TYPE_DATA_EOP				33	 /* End of Packet - 100001 binary*/

/* Masks to mark AAL5 data cells.  EFCI (and RM) cells may also flip bits in the PTI.	*/
#define AMSC_ATM_PAYLOAD_TYPE_DATA_MASK(pti)	 (pti & 1)
#define AMSC_ATM_PAYLOAD_TYPE_AAL5_MASK(pti)	 (pti & 57) /* binary 111001 */

/* Symbolic constants for node types. A node is considered a "user" node, if it has only one	*/
/* outgoing ATM port connection.																*/
#define AMSC_ATM_NODE_TYPE_USER				0
#define AMSC_ATM_NODE_TYPE_NETWORK			1

#define AMSC_ATM_UNI_PORT					0
#define AMSC_ATM_NNI_PORT					1

/* Symbolic Constants for type of next node reached when transmitted through a given port.		*/
/* The node precedence is used in determining whether to assign VPI/VCI to the outgoing			*/
/* call SETUP messages.																			*/
#define AMSC_ATM_NEXT_NODE_ORDER_UNSET		-1
#define AMSC_ATM_NEXT_NODE_ORDER_LOWER		0
#define AMSC_ATM_NEXT_NODE_ORDER_HIGHER		1

/* Symbolic constants for call statuses. */
#define AMSC_ATM_CALL_STATUS_UNKNOWN		   -1	
#define AMSC_ATM_CALL_STATUS_NULL				0
#define AMSC_ATM_CALL_STATUS_CALL_INIT			1
#define AMSC_ATM_CALL_STATUS_OUT_CALL_PROC		3
#define AMSC_ATM_CALL_STATUS_CALL_PRESENT		6
#define AMSC_ATM_CALL_STATUS_CONN_REQUEST		7
#define AMSC_ATM_CALL_STATUS_IN_CALL_PROC		9
#define AMSC_ATM_CALL_STATUS_ACTIVE			   10
#define AMSC_ATM_CALL_STATUS_REL_REQUEST	   11
#define AMSC_ATM_CALL_STATUS_REL_INDICATION    12

/* Symbolic constant for call references. */
#define AMSC_ATM_CALL_REF_NONE	-1

/* Symbolic constant for time calls remain in 'net' call lists. */
#define AMSC_ATM_CALL_REMOVE_TIME 	10.0

/* Symbolic constant for initial stream index values */
#define AMSC_ATM_STRM_UNSET -1

/* Symbolic constants for initial index values. */
#define AMSC_ATM_DEST_ADDR_UNSET	-1
#define AMSC_ATM_ADDR_INVALID		-1
#define AMSC_ATM_PORT_UNSET			-1
#define AMSC_ATM_VPI_UNSET			-1
#define AMSC_ATM_VCI_UNSET			-1
#define AMSC_ATM_DEST_NEIGHBOR		-2

/* Symbolic constants for the values of 	*/
/* ATM cell and signalling packet formats. 	*/
#define AMSC_ATM_PKF_CELL			"ams_atm_cell"
#define AMSC_ATM_PKF_SETUP			"ams_atm_setup_v2"
#define AMSC_ATM_PKF_CALL_PROC		"ams_atm_call_proceeding"
#define AMSC_ATM_PKF_CONNECT		"ams_atm_connect_v2"
#define AMSC_ATM_PKF_CONNECT_ACK	"ams_atm_connect_ack"
#define AMSC_ATM_PKF_RELEASE		"ams_atm_release"
#define AMSC_ATM_PKF_RELEASE_CMPL	"ams_atm_release_complete"
#define AMSC_ATM_PKF_STATUS_ENQ		"ams_atm_status_enquiry"
#define AMSC_ATM_PKF_STATUS			"ams_atm_status"
#define AMSC_ATM_PKF_RESTART		"ams_atm_restart"
#define AMSC_ATM_PKF_RESTART_ACK 	"ams_atm_restart_ack"
#define AMSC_ATM_PKF_ADD_PARTY		"ams_atm_add_party"
#define AMSC_ATM_PKF_ADD_PARTY_ACK	"ams_atm_add_party_ack"
#define AMSC_ATM_PKF_ADD_PARTY_REJ	"ams_atm_add_party_reject"
#define AMSC_ATM_PKF_DROP_PARTY		"ams_atm_drop_party"
#define AMSC_ATM_PKF_DROP_PARTY_ACK	"ams_atm_drop_party_ack"

/* Symbolic constants for the values of ATM signalling packet "message type" field values. */
#define AMSC_ATM_TYPE_NONE				-1
#define AMSC_ATM_TYPE_SETUP				0x05	/*   5 */
#define AMSC_ATM_TYPE_CALL_PROC			0x02	/*   2 */	
#define AMSC_ATM_TYPE_CONNECT			0x07	/*   7 */	
#define AMSC_ATM_TYPE_CONNECT_ACK		0x0E	/*  14 */	
#define AMSC_ATM_TYPE_RELEASE			0x4D	/*  77 */	
#define AMSC_ATM_TYPE_RELEASE_CMPL		0x5A	/*  90 */		
#define AMSC_ATM_TYPE_STATUS_ENQ		0x75	/* 117 */
#define AMSC_ATM_TYPE_STATUS			0x7D	/* 125 */		
#define AMSC_ATM_TYPE_RESTART			0x46	/*  70 */	
#define AMSC_ATM_TYPE_RESTART_ACK 		0x4E	/*  78 */		
#define AMSC_ATM_TYPE_ADD_PARTY			0x80	/* 128 */	
#define AMSC_ATM_TYPE_ADD_PARTY_ACK		0x81	/* 129 */
#define AMSC_ATM_TYPE_ADD_PARTY_REJ		0x82	/* 130 */
#define AMSC_ATM_TYPE_DROP_PARTY		0x83	/* 131 */	
#define AMSC_ATM_TYPE_DROP_PARTY_ACK	0x84	/* 132 */

/* Symbolic constants for call release 'cause' field. */
#define AMSC_ATM_REL_CAUSE_NONE	 				 -1		/* Indicates no cause value.					*/
#define AMSC_ATM_REL_CAUSE_NO_ROUTE				  3		/* No route to destination.						*/
#define AMSC_ATM_REL_CAUSE_VPI_VCI_UNACC		 10		/* VPI/VCI unacceptable.						*/
#define AMSC_ATM_REL_CAUSE_CALL_REJECTED		 21		/* Call rejected by user. 						*/
#define AMSC_ATM_REL_CAUSE_NORMAL				 31		/* Normal, unspecified.							*/
#define AMSC_ATM_REL_CAUSE_VPI_VCI_NOT_AVAIL	 35		/* Requested VPI/VCI not available.				*/
#define AMSC_ATM_REL_CAUSE_USER_CELL_RATE		 51		/* User cell rate unavailable.					*/
#define AMSC_ATM_REL_CAUSE_BCAP_NOT_AVAIL		 58		/* Bearer capability not presently available. 	*/
#define AMSC_ATM_REL_CAUSE_TIMER_EXP			102		/* Recovery on timer expiry.					*/
#define AMSC_ATM_REL_CAUSE_FAILURE              158     /* A Failure has cause this route to die        */
#define AMSC_ATM_REL_CAUSE_FAILURE_RETRY        202     /* A Failure has caused the unsynced routing 	*/

#define	AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE   300		/* Nortel proprietary handing of preferred path */

/* Symbolic constants for timers and timer timeout values. */
#define AMSC_ATM_TIMER_T303				303
#define AMSC_ATM_TIMER_T308				308
#define AMSC_ATM_TIMER_T309				309
#define AMSC_ATM_TIMER_T310				310
#define AMSC_ATM_TIMER_T313				313
#define AMSC_ATM_TIMER_T316				316
#define AMSC_ATM_TIMER_T317				317
#define AMSC_ATM_TIMER_T322				322
#define AMSC_ATM_TIMER_T398				398
#define AMSC_ATM_TIMER_T399				399

#define AMSC_ATM_TIMEOUT_T303			  4.0
#define AMSC_ATM_TIMEOUT_T308			 30.0
#define AMSC_ATM_TIMEOUT_T309			 90.0
#define AMSC_ATM_TIMEOUT_T310			 10.0
#define AMSC_ATM_TIMEOUT_T313			  4.0
#define AMSC_ATM_TIMEOUT_T316			120.0
#define AMSC_ATM_TIMEOUT_T317			 60.0
#define AMSC_ATM_TIMEOUT_T322			  4.0
#define AMSC_ATM_TIMEOUT_T398			  4.0
#define AMSC_ATM_TIMEOUT_T399			 14.0

/* Defines for Cell Loss Priority (CLP) values. */
#define AMSC_ATM_CLP_HIGH		0
#define AMSC_ATM_CLP_LOW		1

/* Maximum slot credit in cells that can ever	*/
/* be accumulated. This value has been computed	*/
/* with the assumption that the TCP MSS can be	*/
/* at most 9180 bytes and can send at most 5	*/
/* packets at any instant. This is a very 		*/
/* typical TCP burst andis worst case			*/
#define	AMSC_ATM_SCHEDULER_MAX_SLOTS	500


/* Defines for possible conformance values. */
#define AMSC_ATM_CONFORM_FALSE		0
#define AMSC_ATM_CONFORM_TRUE		1


/* Defines for possible Usage Parameter Control (UPC) results. */
#define AMSC_ATM_UPC_ACCEPTED		0
#define AMSC_ATM_UPC_TAGGED			1
#define AMSC_ATM_UPC_DISCARDED		2


/* Define UPC category distinction	*/
#define	AMSC_ATM_NON_VBR			0
#define	AMSC_ATM_VBR				1

/* Parameters for available bit rate ABR calls	*/
#define     RIF     			1/16
#define     Mrm     			2
#define     Nrm     			32
#define     RDF     			1/16
#define     TBE     			8192.0
#define     ADTF    			0.5
#define     Trm     			100.0
#define     CDF     			1/16
#define     TCR     			10.0

/* Definitions for the various ABR feedback schemes	*/
#define		AMSC_ATM_FEEDBACK_NONE		0
#define		AMSC_ATM_FEEDBACK_ERICA		1
#define		AMSC_ATM_FEEDBACK_EFCI		2

/* Switch parameters for ERICA					*/
#define		AMSC_AVG_INTVL		0.005
#define		AMSC_TARGET_UTIL	0.9

/* Direction of RM cells for ABR calls			*/
#define		AMSC_DIR_FORWARD	1
#define		AMSC_DIR_REVERSE	0

/* Per VC queue identifier used to create per	*/
/* VC queues in switches						*/
#define		AMSC_PER_VC_QUEUE	 -9
#define     AMSC_PER_CLASS_QUEUE -8

/* Defines Queues for different service categories 	*/
/* Each definition corresponds to the QoS Class		*/
/* definition for the various categories			*/
#define AMSC_QUEUE_TYPE_UNDEF 		-1
#define AMSC_QUEUE_TYPE_CBR	 		 0
#define AMSC_QUEUE_TYPE_RT_VBR	 	 1
#define AMSC_QUEUE_TYPE_NRT_VBR	 	 2
#define AMSC_QUEUE_TYPE_ABR		 	 3
#define AMSC_QUEUE_TYPE_UBR		 	 4
#define AMSC_QUEUE_TYPE_SIGNALING	 5	
#define AMSC_QUEUE_COUNT		 	 6 

/* EFCI status flag carried in data cells		*/
#define		AMSC_EFCI_SET	    128
#define		AMSC_EFCI_UNSET		3

/* Resource management cell	identifier			*/
#define		AMSC_ATM_RM			6

/* The ABR Queue control option flag			*/
#define		AMSC_ATM_QCO_OPTION			0

/* Parameters for the queue control option		*/
#define		AMSC_QCO_T0					1.5e-3	
#define		AMSC_QCO_a					1.15
#define		AMSC_QCO_b					1
#define		AMSC_QCO_QDLF				0.5

/* Maximum index for dimensioned statistics */
#define		AMSC_ATM_MAX_DIMENSION_INDEX	1000

/* Unassigned value for dimension arrays	*/
#define		AMSC_ATM_DIMENSION_UNASSIGNED	-99

/* Statistic dimension not available		*/
#define		AMSC_ATM_DIMENSION_UNAVAILABLE	-2

/* Maximum dimension offset for statistics */
#define		AMSC_ATM_MAX_DIMENSION_OFFSET	20

/* Statistics symbolic constants and declarations for ATM. */
/* Cell loss ratio. */
#define AMS_ATM_CLR_STAT_BASE_DECS											\
	double			ams_atm_total_cells_sent [AMSC_QOS_CLASS_COUNT];		\
	double			ams_atm_total_cells_discarded [AMSC_QOS_CLASS_COUNT];	\
	double			ams_atm_total_cells_sent_per_call [AMSC_ATM_MAX_DIMENSION_INDEX];		\
	double			ams_atm_total_cells_discarded_per_call [AMSC_ATM_MAX_DIMENSION_INDEX];	\
	Stathandle		ams_atm_CLR_global_stat_shandle_per_call [AMSC_ATM_MAX_DIMENSION_INDEX];\
	Stathandle		dpt_atm_ecc_link_CLR_gshandle;							\
	Stathandle		ams_atm_CLR_global_stat_shandle [AMSC_QOS_CLASS_COUNT];	\
	int				ams_atm_CLR_stat_enabled [AMSC_QOS_CLASS_COUNT];		\
	static char*		ams_atm_CLR_stat_name [] =								\
		{																	\
		"ATM.CBR Cell Loss Ratio", 									\
		"ATM.RT_VBR Cell Loss Ratio", 								\
		"ATM.NRT_VBR Cell Loss Ratio", 								\
		"ATM.ABR Cell Loss Ratio",									\
		"ATM.UBR Cell Loss Ratio"									\
		};

#define AMS_ATM_CLR_STAT_EXT_DECS										\
	extern double		ams_atm_total_cells_sent [];					\
	extern double		ams_atm_total_cells_discarded [];				\
	extern double		ams_atm_total_cells_sent_per_call [];			\
	extern double		ams_atm_total_cells_discarded_per_call [];		\
	extern Stathandle	ams_atm_CLR_global_stat_gshandle [];			\
	extern Stathandle	dpt_atm_ecc_link_CLR_gshandle;					\
	extern int			ams_atm_CLR_stat_enabled [];					\
	extern char*		ams_atm_CLR_stat_name [];

/* End-to-end delay. */
#define AMSC_ATM_ETE_GLOBAL_NAME			"ATM.Cell Delay (sec)"
#define AMSC_ATM_ETE_LOCAL_NAME				"ATM.Cell Delay (sec)"	

/* End-to-end cell delay variation. */
#define AMSC_ATM_CDV_GLOBAL_NAME			"ATM.Cell Delay Variation"
#define AMSC_ATM_CDV_LOCAL_NAME				"ATM.Cell Delay Variation"

/* End-to-end delay and CDV for each QoS class global declaration. */
#define AMS_ATM_ETE_CDV_STAT_BASE_DECS			\
	static char*	ams_atm_ETE_global_stat_name [] =		\
		{										\
		"ATM.CBR Cell Delay (sec)",				\
		"ATM.RT_VBR Cell Delay (sec)",			\
		"ATM.NRT_VBR Cell Delay (sec)",			\
		"ATM.ABR Cell Delay (sec)",				\
		"ATM.UBR Cell Delay (sec)"				\
		};										\
												\
	static char*	ams_atm_ETE_local_stat_name [] =	\
		{										\
		"ATM.CBR Cell Delay (sec)",				\
		"ATM.RT_VBR Cell Delay (sec)",     		\
		"ATM.NRT_VBR Cell Delay (sec)",     	\
		"ATM.ABR Cell Delay (sec)",				\
		"ATM.UBR Cell Delay (sec)"				\
		};										\
												\
	static char*	ams_atm_CDV_global_stat_name [] =	\
		{										\
		"ATM.CBR Cell Delay Variation",			\
		"ATM.RT_VBR Cell Delay Variation",		\
		"ATM.NRT_VBR Cell Delay Variation",		\
		"ATM.ABR Cell Delay Variation",			\
		"ATM.UBR Cell Delay Variation"			\
		};										\
												\
	static char*	ams_atm_CDV_local_stat_name [] =	\
		{										\
		"ATM.CBR Cell Delay Variation",			\
		"ATM.RT_VBR Cell Delay Variation",		\
		"ATM.NRT_VBR Cell Delay Variation",		\
		"ATM.ABR Cell Delay Variation",			\
		"ATM.UBR Cell Delay Variation"			\
		};

/* Macros related to the ATM/DR interface */
#define AMSC_ATM_DR_INV_QUERY		0
#define	AMSC_ATM_DR_INV_PACKET		1
#define AMSC_ATM_DR_INV_UPDATE		2
#define AMSC_ATM_DR_INV_OTHER		3
#define AMSC_ATM_DR_INV_START		4

/* Route query constants for special ports. */
#define AMSC_ATM_DR_PORT_HIGHER_LAYER	-1
#define AMSC_ATM_DR_PORT_UNKNOWN		-2
#define AMSC_ATM_DR_RTE_INDEX_UNSPEC	-1


/***** Cell field numerical indices for faster lookup. ******/
#define AMS_ATM_CELL_FIELD_BASE_DECS			\
int		AmsI_CF_VPI_Index, 		AmsI_CF_VPI_Type, 		AmsI_CF_VPI_Size;		\
int		AmsI_CF_VCI_Index, 		AmsI_CF_VCI_Type, 		AmsI_CF_VCI_Size;		\
int		AmsI_CF_CLP_Index, 		AmsI_CF_CLP_Type, 		AmsI_CF_CLP_Size;		\
int		AmsI_CF_PT_Index, 		AmsI_CF_PT_Type, 		AmsI_CF_PT_Size;		\
int		AmsI_CF_Payload_Index, 	AmsI_CF_Payload_Type, 	AmsI_CF_Payload_Size;	\
int		AmsI_CF_Port_Index, 	AmsI_CF_Port_Type, 		AmsI_CF_Port_Size;

#define AMS_ATM_CELL_FIELD_EXT_DECS			\
extern int		AmsI_CF_VPI_Index, 		AmsI_CF_VPI_Type, 		AmsI_CF_VPI_Size;		\
extern int		AmsI_CF_VCI_Index, 		AmsI_CF_VCI_Type, 		AmsI_CF_VCI_Size;		\
extern int		AmsI_CF_CLP_Index, 		AmsI_CF_CLP_Type, 		AmsI_CF_CLP_Size;		\
extern int		AmsI_CF_PT_Index, 		AmsI_CF_PT_Type, 		AmsI_CF_PT_Size;		\
extern int		AmsI_CF_Payload_Index, 	AmsI_CF_Payload_Type, 	AmsI_CF_Payload_Size;	\
extern int		AmsI_CF_Port_Index, 	AmsI_CF_Port_Type, 		AmsI_CF_Port_Size;	

/* For grouping of physical ports into logical port. */
#define		max_groupable_phy_port_num		32


/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		 		ENUMERATED TYPES		   */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

/* Enumerated data type to keep track of	*/
/* of the status of a given ATM connection	*/
typedef enum
	{
	AtmC_Conn_Status_Unset			= -1,
	AtmC_Conn_Status_Call_Proc 		= 0,
	AtmC_Conn_Status_Established 	= 1,
	AtmC_Conn_Status_Release		= 2
	} AtmT_Conn_Status;
	
/* Enumerated data type to categorize the	*/
/* connection type.							*/
typedef enum
	{
	AtmC_Conn_Type_Unknown = -1,
	AtmC_Conn_Type_SVC,
	AtmC_Conn_Type_SVP,
	AtmC_Conn_Type_PVC,
	AtmC_Conn_Type_PVP,
	AtmC_Conn_Type_SPVC,
	AtmC_Conn_Type_SPVP
	} AtmT_Conn_Type;


/* Dynamic Routing protocol that is being used in the  	*/
/* network. This is a simulation attribute declared in	*/
/* the ams_atm_rte process model.					    */
typedef enum 
	{
	AmsC_Rte_Protocol_DVDR = 0,
	AmsC_Rte_Protocol_Exp_PNNI = 1,
	AmsC_Rte_Protocol_An_PNNI = 2,
	AmsC_Rte_Protocol_Undef
	}AmsT_Rte_Protocol;

/* Define the type of pool specific for ATM in Qm Package */
typedef enum
     {
		 AtmT_Mother_Pool = OMSC_MOTHER_POOL,
		 AtmT_Per_Class_Pool,
		 AtmT_Per_VC_Pool
	 } AtmT_Queue_Pool_Type;


/* Define UPC options	*/
typedef enum
	{
		AtmT_UPC_Scheme_CBR,
		AtmT_UPC_Scheme_CBR0,
		AtmT_UPC_Scheme_CBR0TAG,
		AtmT_UPC_Scheme_VBR1,
		AtmT_UPC_Scheme_VBR2,
		AtmT_UPC_Scheme_VBR3,
		AtmT_UPC_Scheme_ABR,
		AtmT_UPC_Scheme_UBR1,
		AtmT_UPC_Scheme_UBR2
	} AtmT_UPC_Scheme;

typedef enum
	{
		AtmT_UPC_Config_Option_Default,
		AtmT_UPC_Config_Option_All_On,
		AtmT_UPC_Config_Option_All_Off,
		AtmT_UPC_Config_Option_SVC_On,
		AtmT_UPC_Config_Option_SVC_Off
	} AtmT_UPC_Config_Option;

typedef enum
	{
	AtmT_UPC_Action_None,
	AtmT_UPC_Action_Tag,
	AtmT_UPC_Action_Discard
	} AtmT_UPC_Action;

/* AAL1 Mode	*/
typedef enum
	{
	AtmT_AAL1_Default = -1,
	AtmT_AAL1_SDT_Mode,
	AtmT_AAL1_PFC_Mode,
	AtmT_AAL1_FEC_Mode
	} AtmT_AAL1_Mode;

/* Bandwidth Allocation Mechanisms	*/
typedef enum
	{
	AtmC_Dynamic_Allocation = 0,
	AtmC_Fixed_Allocation = 1
	} AtmT_Bw_Allocation;

/* Vendor */
typedef enum
	{
	AtmC_Vendor_Generic,
	AtmC_Vendor_Nortel
	} AtmC_Vendor;

/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		 		DATA STRUCTURES			   */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

/* Structure to store switch module information. */
typedef struct
	{
	Objid		sw_module_id;
	int			to_sw_stream_index;
	} AtmT_Switch_Info;


/* Structure to store Quality of Service information per VP. 	*/
/* Specific values for QoS parameters could be stored here,		*/
/* but are not in this standard model.							*/
typedef struct
	{
	int			the_class;
	} AtmT_QoS_Desc;


/* Structure to store a VPC/VCC's conformance data. 		*/
/* CLP=0 cell conformance parameters are denoted by "0".	*/
/* Otherwise, parameters refer to aggregate CLP=0+1 traffic */
typedef struct
	{
	double	X;
	double	X0;
	double	LCT;
	double	LCT0;
	double	Increment;
	double	Increment0;
	double	Limit;
	double	X_SCR;
	double	X_SCR0;
	double	LCT_SCR;
	double	LCT_SCR0;
	double	Increment_SCR;
	double  Increment_SCR0;
	double	Limit_SCR;
	double	Limit_SCR0;
	} AtmT_Conformance_Data;


/* Structure for the AAL parameter information. This is used	*/
/* to carry AAL parameters in the SETUP message. This ds gets	*/
/* filled from the information obtained in an ICI from the		*/
/* AAL module.													*/
typedef struct
	{
	int							AAL1_Traffic_Subtype;
	double						AAL1_Constant_Bit_Rate;	
	int							AAL1_Partial_Fill_Size;		
	int							AAL1_Structured_Data_Size;	
	Boolean						AAL1_FEC_Enable;				
	double						AAL2_Peak_Cell_Rate;			
	int							AAL34_MID_Range;				
	} AtmT_AAL_Params;

typedef struct
	{
	Boolean	vc_active;
	} AtmT_Port_VC_Status;

/* Structure that contains ABR information */
typedef struct
	{
	double		icr;
	double		acr;
	double		ccr;
	double		ccr_frm;
	double		er;
	Boolean		er_calculated;
	int			count;
	int			CI_VC;
	int			CI;
	int			NI;
	int			unack;
	double		last_RM;
	Boolean		turn_around;
	Boolean		first_turn;
	double		ccr_ta;
	double		er_ta;
	double		mcr_ta;
	int			CI_TA;
	int			NI_TA;
	double		time_to_send;
	int			vc_active;
	double		slot_credit;
	} AtmT_ABR_Parms;

/* Information for ATM Simulation Efficiency */
typedef struct
	{
	Objid		dest_trans_id;
	int			dest_trans_stream;
	double		prop_delay;
	} AtmT_EffTrans_Info;

/* Information regarding a failure event. */
typedef struct
 	{
 	int 		cause_val;
 	int			failed_port;
 
 	Objid 		failed_link_id;
 	int 		call_count;
 	int 		call_rerouted_count;
 
 	char		trunk_name [256];
	Objid       src_node_id;
	Objid       dest_node_id;
	char*       src_port;
	char*       dest_port;
	int         num_spvcs;
	List * 		calls_failed_list_ptr;
	} AtmT_Failure_Info;

typedef struct
	{
	Objid		link_objid;
	Objid		src_node_id;
	Objid		dest_node_id;
	int			src_port;
	int			dest_port;
	int			int_port;
	int			num_spvcs;
	double 		static_bandwidth;
	double		bandwidth_allocated;
	} AtmT_Trunk_Report_Info;

/* Structure to store individual call information. */
typedef struct
	{
	int						call_ref;
	Boolean					calling_switch;
	int						to_src_retry_count;
	int						to_dest_retry_count;
	int						status;
	int						dest_atm_addr;
	int						dest_nsap;
	int						calling_party_address;
	int						local_minor_port;
	int						remote_minor_port;
	int						to_dest_port;
	int						to_dest_vpi;
	int						to_dest_vci;
	Boolean					dest_qstat_written;
	int						to_src_port;
	int						to_src_vpi;
	int						to_src_vci;
	Boolean					EPD_activated;
	Boolean					PPD_activated;
	Boolean					src_qstat_written;
	Ici*					aal_handle_ptr;
	Ici*					vc_handle_ptr;
	Prohandle				prohandle;
	double					stale_time;
	AtmT_QoS_Desc			qos_desc;
	int						AAL_type;
	AtmT_Conn_Type			conn_type;
	AtmT_Conformance_Data	to_dest_conf_data;
	AtmT_Conformance_Data	to_src_conf_data;
	AmsT_Traf_Contract*		traf_contract_ptr;
	AmsT_Stat_Data			ete_stat_data;
	AtmT_AAL_Params*		aal_params_struct_ptr;
	AmsT_QoS_Parms*			qos_parms_ptr;
	Boolean					acr_stat_written;
	PnniT_DTL_Info*			dtl_ie;
	Boolean					route_list_print_active;
 	List*					reroute_list_ptr;
	} AtmT_Call_Desc;

/* Structure to store call information for printing */
typedef struct
	{
	Objid	dest_node_objid;
	Objid	src_node_objid;
	int		call_ref_num;
	} Call_Info;

/* Structure to store queue information for printing */
typedef struct
	{
	int		call_ref_num;
	Objid	dest_node_objid;
	Objid	src_node_objid;
	int		queue_index;
	int		port_number;
	} Queue_Info;



typedef struct
	{
	OmsT_Dim_Stat_Handle	load_bits_local_shandle;
	OmsT_Dim_Stat_Handle	load_bps_local_shandle; 

	OmsT_Dim_Stat_Handle	load_cells_local_shandle; 
	OmsT_Dim_Stat_Handle	load_cps_local_shandle; 

	OmsT_Dim_Stat_Handle	thru_bits_local_shandle; 
	OmsT_Dim_Stat_Handle	thru_bps_local_shandle; 

	OmsT_Dim_Stat_Handle	thru_cells_local_shandle; 
	OmsT_Dim_Stat_Handle	thru_cps_local_shandle; 

	OmsT_Dim_Stat_Handle	util_local_shandle; 

	/* State for tracking the amount of routed background utilization */
	/* traffic for each call for which we are keeping stats.		  */
	OmsT_Bgutil_Routed_State*	load_bgutil_routed_state_ptr; 
	double						load_last_stat_update_time; 

	OmsT_Bgutil_Routed_State* 	thru_util_bgutil_routed_state_ptr; 
	double						thru_util_last_stat_update_time; 

	/* Remember the allocated bandwidth for each call for which we are keeping stats. */
	double	thru_allocated_bandwidth;
	double  load_allocated_bandwidth; 
	} AtmT_Conn_Stat_Handles;

typedef struct
	{
	/* Connection status					*/
	AtmT_Conn_Status	conn_status;

	/* Connection Type						*/
	AtmT_Conn_Type		conn_type;
	Boolean				svcc_connection;

	/* Connection Name						*/
	char*				conn_name;

	/* Time when this call started			*/
	double				call_start_time;

	/* For PVC/SPVP, time when connection will be torn down.	*/
	double			spvx_deletion_time;

	/* Application-call control interface	*/
	/* information.							*/
	Objid				apl_mod_id;
	Objid				call_control_mod_id;
	Ici*				conn_iciptr;
	int					from_cc_to_apl_stream_index;
	int					from_apl_to_cc_stream_index;

	/* Port/VPI/VCI information				*/
	int		vpi_value;
	int		vci_value;
	int		port_value;

	/* Ingress Parameters	*/
	char	ingress_port_name [128];
	int		ingress_vpi;
	int		ingress_vci;

	/* Egress Parameters	*/
	char	egress_port_name [128];
	int		egress_vpi;
	int		egress_vci;

	/* Informtion about the called party	*/
	/* and the calling party.				*/
	int				called_party_address;
	int				called_party_sap;
	int				calling_party_address;
	AtmT_Node_Id*	calling_party_node_id;
	AtmT_Node_Id*	called_party_node_id;
	int				local_minor_port;
	int				remote_minor_port;

	/* Information about the AAL type and	*/
	/* AAL parameters						*/
	int		aal_type;
	Ici*	aal_params_iciptr;

	/* Is SSCOP required for this connection */
	int		sscop_status;

	/* Traffic contract information.		*/
	int					qos_class;
	AmsT_QoS_Parms*		qos_params_ptr;
	AmsT_Traf_Contract*	traffic_contract_ptr;

	/* IP Traffic characteristics */
	AmsT_Traf_Characteristic_Desc*	in_char_desc_ptr;
	AmsT_Traf_Characteristic_Desc*	out_char_desc_ptr;
	
	/* Information used by the AAL and the 	*/
	/* ATM layer when processing data of	*/
	/* this connection.						*/
	Ici*				apl_layer_handle_ptr;
	Ici*				aal_handle_ptr;
	Ici*				vc_handle_ptr;

	/* Node objids of source and destination*/
	/* UNI nodes used by ATM_layer to annot-*/
	/* -ate VC based statistics.			*/
	Objid				src_node_objid;
	Objid				dest_node_objid;

	/* Stathandles to register connection 	*/
	/* based statistics.					*/
	AtmT_Conn_Stat_Handles*		conn_stat_handles_ptr;

	/* Flag to indicate if a client module	*/
	/* has registered to use this connection*/
	/* handle created by itself or some 	*/
	/* other module.						*/
	Boolean				client_reg_status;
	} AtmT_Conn_Info;
  
typedef AtmT_Conn_Info*	AtmT_Connection_Handle;

/* Structure to store individual VC information. */
typedef struct
	{
	AmsT_Vc_Status		status;
	OmsT_Qm_Queue_Info  *qinfo_ptr;
	
	int					qos_level_list_index;
	Boolean				forward_flag;
	int					next_output_port;
	int					next_output_vpi;
	int					next_output_vci;
	double				alloc_bandwidth;
	AtmT_Call_Desc*		call_desc_ptr;
	AtmT_Conn_Info*		connection_handle;
	Boolean				to_dest_dir;
	AtmT_ABR_Parms*		abr_parms;
	} AtmT_VC_Desc;


typedef struct
	{
	int					cell_buffer_no;
	OmsT_Qm_Queue_Info*	qinfo_ptr;   	/* Pointer to the qm_queue_info   */
	int                 queue_type;   	/* per vc, signaling or per class */
	AtmT_Bw_Allocation	bandwidth_allocation; /* Type of allocation - dynamic or fixed	*/
	int					list_index;
	double				max_avail_bw;
	double				max_alloc_bw;
	double				min_guaran_bw;
	double				min_guaran_avail_bw;
	double*				shared_bw_ptr;
	double				oversub_factor; /* Oversubscription for this queue	*/
	int					qos_class;
	AmsT_QoS_Parms*		qos_parms_ptr;
	} AtmT_QoS_Level;


/* Structure to store individual VP information. */
typedef struct
	{
	AmsT_Vp_Status		status;
	double				total_bandwidth;
	double				avail_bandwidth;
	double				cost;
	Boolean				vp_switched;
	int					next_output_port;
	int					next_output_vpi;
	AtmT_QoS_Desc		qos_desc;
	AtmT_QoS_Level*		qos_level_aptr [AMSC_QUEUE_COUNT];	/* Dynamic Available Queue BW */
	AmsT_Traf_Parms*	traf_parms_ptr;	/* Static Traffic Parameters of the PVP	*/
	int					avail_vc_count;
	int					vc_count;
	AtmT_VC_Desc		** vc_array;
	} AtmT_VP_Desc;


/* Structure to store array of VP descs per output port. */
typedef struct
	{
	int					avail_vp_count;
	int					vp_count;
	AtmT_VP_Desc*		vp_array;
	} AtmT_VP_Data;

typedef struct
	{
	int		port;
	int		vpi;
	int		vci;
	} AtmT_VC_ID;

/* Structure used to store the static queue information   */
/* This data structure is used in accordance with the oms */
/* buffers                                                */
typedef struct
	{
	int					the_class;
	int					max_bufsize;
	int					efci_thres;
	int					epd_thres;
	int                 clp0ppd_thres;
	int                 clp1epd_thres;
	int                 clp0epd_thres;
	int                 clp1ppd_thres;
	double				max_alloc_bw;
	double				min_guaran_bw;
	double				oversub_factor;
	AtmT_VC_ID**		vc_id_ptr;
	Boolean				per_vc_flag;
	int                 queue_label;     		/* Used for reporting stats */
	int					queue_weight;
	AtmT_Bw_Allocation  bandwidth_allocation; 	/* Type of allocation - dynamic or fixed  */
	} AtmT_Queue_Configuration;
	 
/* Symbolic constants for the cell buffer priority types. */
#define AMSC_ATM_CELL_BUFFER_PRIORITY_LOW		1
#define AMSC_ATM_CELL_BUFFER_PRIORITY_HIGH		2

/* Structure to store an individual queue priority data. */
typedef struct
	{
	int		priority_type;
	int		next_queue;
	int		queue_counter;
	int		queue_weight;
	} AtmT_Queue_Priority;


/* Structure to store cell buffer priority scheme data. */
typedef struct
	{
	int					highest_priority_queue;
	int					next_rr_queue;
	AtmT_Queue_Priority	*queue_priority;
	int					queue_counter_sum;
	int					queue_weight_sum;   
	int					service_scheme;
	} AtmT_Priority_Data;

/* Structure to store the IMA specific information. */
typedef struct
	{
	char*				ima_group_name;				/* Name of the IMA group  */
	int					physical_port_count;		/* How many ports are part of the group? */	
	int					next_tx_index;				/* Next transmitter if logical */
	int*				port_status_array;			/* Array to store failure/recovery information */
	double				current_total_bandwidth;	/* The bandwidth can change during sim if IMA is used. */
	double				member_port_bandwidth;		/* The BW of member ports. Must be uniform. */
	List**				per_port_flow_id_lists;		/* One list of flow id pairs for each physical port. */
	} AtmT_Ima_Data;

/* Structure to define a pair of flow ids	 */
/* necessary for flow id swapping as a flow  */
/* gets split among the physical ports of an */
/* IMA link.								 */
typedef struct
	{
	double				in_flow;
	double				out_flow;
	} AtmT_Ima_Flow_Pair;

/* Structure to store individual ATM port information. 	*/
typedef struct
	{
	/* Port Identifier									*/
	int					port_id;
	double				admin_cost;
	double				ref_bandwidth;

	/* Port resource information						*/
	int					max_call_count;
	int					current_call_count; /* Number of current calls 	*/
											/* going through the port	*/
	double				total_bandwidth;
	double				avail_bandwidth_in;
	double				avail_bandwidth_out;
	double				cell_tx_delay;

	/* Shared bandwidth pool information	*/
	double				total_shared_bandwidth;
	double				avail_shared_bandwidth;

	/* ABR per port parameters	*/
	double				abr_capacity;
	int					no_abr_cells_input;
	int					no_active_abr_sources;
	int					prev_no_cells_input;
	int					prev_no_active_sources;
	double				prev_load_factor;
	double				prev_fairshare;
	double				prev_maxERcurrent;
	double				prev_maxERprevious;
	int					current_interval;
	int					least_slot_offset;

	/* Used to determine which node controls the VPI	*/
	/* and VCI assignments on the link connected to		*/
	/* this port.										*/
	int					next_node_order;

	/* Link Reservation and Utilization statistics */
	Stathandle*			atm_link_static_util_shandle;	
	Stathandle*			atm_link_static_qos_class_util_shandle [5];
	Stathandle*			atm_link_static_util_shandle_mbps;	
	Stathandle*			atm_link_static_qos_class_util_shandle_mbps [5];

	/* Different QoS Class usage per port parameters */
	double				qos_class_used_bandwidth [5];

	/* Information related to efficient transmission */
	AtmT_EffTrans_Info  eff_trans_info;

	AtmT_VP_Data  		vp_data;
	AmsT_Traf_Contract*	sigc_traf_con_ptr;

	/* Queue Information */
	OmsT_Qm_Info        *qm_info;
	Boolean             per_vc_queues_used;
	void                **default_qconfig_pptr;

	/* Internal Node architecture info	*/
	Objid				node_id;
	Objid*				link_id;
	Objid*				pttx_id;
	Objid*				ptrx_id;
	int*				trans_in_stream_index;
	int*				sw_out_stream_index;
	int					port_type;					/* UNI or NNI port */

	/* This is a flag used to parse the link condition, */
	/* with the aim of eliminating statically failed    */
	/* links from the shortest path computations of ATM */
	/* Distance Vector. 										 */
	int					initial_link_condition; 
	
	/* Information used by PNNI */
	int					aggregation_token;
	int					admin_weight_array [AMSC_QOS_CLASS_COUNT];
	int*				nbr_atm_address_ptr;
	Objid				nbr_trans_mod_id;

	/* Information used for IMA feature */
	Boolean				logical_port;				/* Is this port part of an IMA group? */
	AtmT_Ima_Data*		ima_desc_ptr;				/* Structure with IMA specific information. */
	} AtmT_Port_Desc;


/* Structure to store array of ATM port descs. */
typedef struct
	{
	int					port_count;
	AtmT_Port_Desc*		port_array;
	} AtmT_Port_Data;


/* Structures for storing mappings between input streams	*/
/* at translation module to input port numbers.				*/
typedef struct
	{
	int					stream_count;
	int*				port_array;
	char**				port_name_array;
	} AtmT_Strm_Port_Map;

/* Describes whether the node is a UNI or NNI node. */
typedef enum
	{
	AtmC_UNI_Node,
	AtmC_NNI_Node
	}AtmT_Node_Type;


/* Structures for storing mappings between external port	*/
/* numbers (visisble to users) to internal port numbers.	*/
typedef struct
	{
	int					port_count;
	int*				port_array;
	} AtmT_Ext_Int_Port_Map;


typedef struct
	{
	int						atm_address;
	Boolean					vp_state_configured;
	AtmT_Port_Data			port_data;
	AtmT_Strm_Port_Map		in_stream_map;
	PrgT_Mapping_Handle		call_mapping;
	Boolean					compound_cell_is_enabled;
	Boolean					routing_eff_is_enabled;
	Boolean					transmission_eff_is_enabled;
	AtmT_Ext_Int_Port_Map	ext_int_port_map;			/* For Preferred Routing	*/
	AtmT_Node_Type      	node_type;

	/* Info on the number of calls allowed and the		*/
	/* the number of active calls on this node			*/
	int						max_call_count;
	int						current_call_count;

	Boolean					pnni_overload;
	int						dim_index;					/* For ATM VC Stats	*/

	/* Object ID for the ATM Parameters attribute	*/
	/* All other processes use this Objid to access	*/
	/* their respective attributes needed			*/
	Objid					atm_params_child_objid;
	
	/* Flag indicating the device vendor. */
	AtmC_Vendor				device_vendor;
	} AtmT_ATM_State;


/* Structure to share information in management processes. */
typedef struct
	{
	AtmT_ATM_State*			asptr;
	Objid					layer_module_objid;
	Objid					tlx_module_objid;
	int						to_layer_strm_index;
	AtmT_Dr_Route_Info*		rte_info_ptr;
	AtmT_Connection_Handle*	sig_conn_handle_ptr;
	AmsT_Neighbor_Data*		neighbor_data_ptr;
	int						spvc_retry_attempts;
	OmsT_Dist_Handle		spvc_retry_timer_dsptr;
	Boolean					routes_export;
	} AtmT_Mgmt_Interface;


/* Stucture to share trace information for call signalling message procedures. */
typedef struct
	{
	Boolean			label_trace;
	AtmT_ATM_State*	asptr;
	char*			pid_str;
	} AtmT_Trace_Info;

	
/* Structure and constants definitions for ATM/DR interfaces. */
typedef struct
	{
	int				type;
	Packet*			pkptr;
	int				dest_node_addr;
	AtmT_QoS_Desc	qos_desc;
	int				route_index;
	int				output_port;
	} AtmT_Dr_Invargs;

/* Structure for ATM Source Information */
typedef struct
 	{
 	Objid   node_id;
 	Boolean pvx_source;
 	} AtmT_PVX_Source_Info;
 
typedef enum
 	{
 	AtmC_Source_Status_Get          = -1,
 	AtmC_Source_Status_Set_False    = 0,
 	AtmC_Source_Status_Set_True  	= 1
 	} AtmT_Source_Status;
 
typedef struct
	{
	int			call_ref;
	char		calling_party_name [128];
	char		called_party_name [128];
	List * 		reroute_list_ptr;
	int			release_cause_value;
	} AtmT_Call_Failure_Reroute_Info;

typedef struct
	{
	AtmT_UPC_Config_Option		upc_config_option;
	AtmT_UPC_Scheme				upc_scheme;
	AtmT_UPC_Action				upc_action_bucket1;
	AtmT_UPC_Action				upc_action_bucket2;
	} AtmT_UPC_Config;


/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										 */	
/*		 	FUNCTION PROTOTYPES		     */		
/*										 */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*  Includes declaration of functions	 */
/*  defined in the following external	 */
/*  files.								 */
/* 		1. ams_atm_support				 */
/* 		2. ams_atm_notif_log_support	 */
/* 		3. ams_tm_support				 */
/*										 */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

/*--------------------------------------------------------------------*/
/* Declarations of functions defined in ams_atm_support external file */
/*--------------------------------------------------------------------*/
ATMC_EXPORT void					ams_atm_switch_info_add (List*, Objid, int);
ATMC_EXPORT AtmT_Switch_Info*		ams_atm_switch_list_compress (List* sw_list_ptr, int* sw_cnt_ptr);
ATMC_EXPORT void					ams_atm_vp_elements_add (AtmT_Port_Desc*, int);
ATMC_EXPORT void					ams_atm_vc_elements_add (AtmT_VP_Desc*, int);
ATMC_EXPORT void					ams_atm_stream_port_map_configure (AtmT_ATM_State*, Objid);

ATMC_EXPORT int*					ams_atm_stream_port_map_array_create (int);
ATMC_EXPORT char*					ams_atm_port_name_map_array_create (int);
ATMC_EXPORT void					ams_atm_port_buffer_data_print (AtmT_Port_Desc* pdesc_ptr);
ATMC_EXPORT void					ams_atm_port_data_display (AtmT_ATM_State* asptr);
ATMC_EXPORT void					ams_atm_call_status_to_string (int, char*);
ATMC_EXPORT void					ams_atm_vc_print (AtmT_VC_Desc* vc_ptr, int vci_value);

ATMC_EXPORT void					ams_atm_vp_print (AtmT_VP_Desc* vp_ptr, int vpi_value);
ATMC_EXPORT void					ams_atm_port_state_print (AtmT_Port_Desc* pdesc_ptr);
ATMC_EXPORT void					ams_atm_state_print (AtmT_ATM_State* atm_state_ptr);
ATMC_EXPORT AtmT_ATM_State* 		ams_atm_state_info_get (Objid object_mod_id);
ATMC_EXPORT AtmT_Call_Desc* 		ams_atm_call_desc_create (void);
ATMC_EXPORT AtmT_Call_Desc*			ams_atm_call_add (PrgT_Mapping_Handle call_mapping, int);
ATMC_EXPORT void					ams_atm_call_stale (PrgT_Mapping_Handle call_mapping, int);

ATMC_EXPORT void					ams_atm_call_remove (PrgT_Mapping_Handle call_mapping, int);
ATMC_EXPORT AtmT_Call_Desc*			ams_atm_call_access (PrgT_Mapping_Handle call_mapping, int);
ATMC_EXPORT AtmT_Call_Desc*         ams_atm_call_find (PrgT_Mapping_Handle call_mapping, int, int, int);
ATMC_EXPORT void					ams_atm_call_print (AtmT_Call_Desc*);
ATMC_EXPORT PrgT_Mapping_Handle		ams_atm_call_mapping_create (void);
ATMC_EXPORT void					ams_atm_call_mapping_scrub (PrgT_Mapping_Handle call_mapping, int);
ATMC_EXPORT void					ams_atm_call_mapping_print (PrgT_Mapping_Handle call_mapping);

ATMC_EXPORT Compcode 				ams_atm_avail_vp_vc_find (AtmT_ATM_State*, int, int*, int*, AmsT_Traf_Contract*, 
											AmsT_QoS_Parms*, int, Boolean, PnniT_Crankback_IE*);
ATMC_EXPORT AtmT_VC_Desc*		 	ams_atm_vp_vc_alloc (AtmT_ATM_State*, int, int, int, int, AmsT_Traf_Contract*, 
											AmsT_QoS_Parms*, Boolean);
ATMC_EXPORT int 					ams_atm_vp_alloc (AtmT_ATM_State*, int, int, int, AmsT_Traf_Contract*, AmsT_QoS_Parms*, Boolean);  
ATMC_EXPORT void					ams_atm_port_vp_vc_verify (AtmT_ATM_State*, int, int, int);
ATMC_EXPORT Boolean					ams_atm_vp_vc_is_free (AtmT_ATM_State*, int, int, int, int*);
ATMC_EXPORT Boolean					ams_atm_vp_is_free (AtmT_ATM_State*, int, int);
ATMC_EXPORT Boolean					ams_atm_vp_supports_traffic (AtmT_ATM_State*, int, int,
											AmsT_Traf_Contract*, AmsT_QoS_Parms*, int, Boolean);
ATMC_EXPORT Boolean					ams_atm_max_node_call_count_reached (AtmT_ATM_State* state_ptr); 
ATMC_EXPORT Boolean					ams_atm_max_port_call_count_reached (AtmT_Port_Desc* port_desc_ptr, int port_value);
ATMC_EXPORT void					ams_atm_node_call_count_increment (AtmT_ATM_State* atm_state_ptr);
ATMC_EXPORT void					ams_atm_node_call_count_decrement (AtmT_ATM_State* atm_state_ptr);
ATMC_EXPORT void					ams_atm_port_call_count_increment (AtmT_ATM_State*, int);
ATMC_EXPORT void					ams_atm_port_call_count_decrement (AtmT_ATM_State*, int);
ATMC_EXPORT void					ams_atm_vp_vc_free (AtmT_ATM_State*, int, int, int);
ATMC_EXPORT void					ams_atm_vp_free (AtmT_ATM_State*, int, int);
ATMC_EXPORT int						ams_atm_vp_vc_call_ref (AtmT_ATM_State*, int, int, int);
ATMC_EXPORT void					ams_atm_vp_vc_call_ref_free (AtmT_ATM_State*, int, int, int, int);
ATMC_EXPORT void					ams_atm_message_trace (AtmT_Trace_Info* ti_ptr, int call_ref, const char* message_string);
ATMC_EXPORT void				    ams_atm_setup_message_send (AtmT_Trace_Info*, AtmT_Connection_Handle, int, int, int, 
																int, int,  Boolean, AmsT_Traf_Contract*, int, int, int, 
																int, int, int, int, AtmT_AAL_Params*, AmsT_QoS_Parms*, Objid,
																int, PnniT_DTL*, List*, List*, AtmT_Node_Id*, AtmT_Node_Id*, 
																char*, int, int);

ATMC_EXPORT void					ams_atm_proceeding_message_send (AtmT_Trace_Info*, AtmT_Connection_Handle, int, int, 
																	 int, int, int, Boolean, AtmT_Conn_Type);
ATMC_EXPORT void					ams_atm_connect_message_send (AtmT_Trace_Info*, AtmT_Connection_Handle, int, int, 
																  int, int, int, Boolean, AmsT_Traf_Contract*, Objid, AtmT_Conn_Type);
ATMC_EXPORT void					ams_atm_connect_ack_message_send (AtmT_Trace_Info*, AtmT_Connection_Handle, int, int, int);
ATMC_EXPORT void					ams_atm_release_message_send (AtmT_Trace_Info*, AtmT_Connection_Handle, int, int, int, int);
ATMC_EXPORT void					ams_atm_release_complete_message_send (AtmT_Trace_Info*, AtmT_Connection_Handle, int, int, int, int, PnniT_Crankback_IE*);

ATMC_EXPORT void 					ams_atm_traffic_parameters_obtain (AmsT_Traf_Parms*, AmsT_Traf_Contract*);

ATMC_EXPORT Evhandle				ams_atm_timer_schedule (AtmT_Trace_Info*, int);
ATMC_EXPORT void					ams_atm_timer_cancel (AtmT_Trace_Info*, int, Evhandle);
ATMC_EXPORT void					ams_atm_protocol_violation (const char*);
ATMC_EXPORT Compcode 				ams_atm_call_route (AtmT_Dr_Route_Info*, int, int, int, int*);
ATMC_EXPORT Compcode 				ams_atm_call_route_on_port (AtmT_Dr_Route_Info*, int, int, int);
ATMC_EXPORT void					ams_atm_release_cause_to_string (int, char*);
ATMC_EXPORT Boolean					ams_atm_pref_route_process (List*, AtmT_Call_Desc*, AtmT_ATM_State*, Objid, int*, int*);
ATMC_EXPORT int						ams_atm_obtain_next_pref_node (List*, AtmT_Call_Desc*);
ATMC_EXPORT Boolean					ams_atm_is_direct_neighbor (AtmT_ATM_State*, int, int);

ATMC_EXPORT void					ams_atm_switch_list_print (AtmT_Switch_Info*, List*, int);
ATMC_EXPORT void 					ams_atm_cell_field_indices_get (void);
ATMC_EXPORT void 					ams_atm_address_resolve (int*, Objid);
ATMC_EXPORT void					ams_atm_CLR_stats_discard_update (int, Packet*, int);
ATMC_EXPORT void					ams_atm_CLR_stats_accept_update (int);

ATMC_EXPORT void					ams_atm_CLR_stats_sent_update (int, Packet*, int);
ATMC_EXPORT void					ams_atm_CLR_stats_init (void);
ATMC_EXPORT void					ams_atm_conformance_data_init (AtmT_Conformance_Data*, 
											AmsT_Traf_Contract*, Boolean);
ATMC_EXPORT void                    ams_atm_pvp_conformance_data_init (AtmT_Conformance_Data*,
											AmsT_Traf_Parms*, Boolean);
ATMC_EXPORT int						ams_atm_vc_gcra (AtmT_VC_Desc *, int, int, int, Boolean);
ATMC_EXPORT int						ams_atm_vc_gcra_scr (AtmT_VC_Desc*, int, int, int, Boolean);

ATMC_EXPORT int						ams_atm_upc (AtmT_VC_Desc*, Packet*, int, int, int, AtmT_UPC_Config*);
ATMC_EXPORT int 					ams_atm_cell_count_obtain (AtmT_ATM_State*, Packet*);
ATMC_EXPORT AtmT_AAL_Params*		ams_atm_aal_params_struct_create (Ici*, int);
ATMC_EXPORT Ici*					ams_atm_aal_params_ici_create (AtmT_AAL_Params*, int);
ATMC_EXPORT AtmT_AAL1_Mode			ams_atm_aal1_proc_mode_determine (int, int, int);
ATMC_EXPORT double					ams_atm_aal1_cell_interarrival_time_determine (double, int, int,  
																	AtmT_AAL1_Mode, double*, double*);
ATMC_EXPORT int						ams_atm_aal1_pkt_size_determine (int, int, AtmT_AAL1_Mode);
ATMC_EXPORT void					ams_atm_issue_pvc_setup_request (int src_atm_addr, int dest_atm_addr, 
											int conn_ref, AmsT_Traf_Contract* traf_cont_ptr, 
											int qos_class, AmsT_QoS_Parms* qos_parms_ptr, 
											int aal_type, int sap_id, Ici* upper_layer_iciptr, 
											Objid aal_objid);

ATMC_EXPORT int						ams_atm_next_node_order_get (AtmT_ATM_State*, int);
ATMC_EXPORT Compcode				ams_atm_obtain_atm_address (Objid node_objid, int* atm_address_ptr);
ATMC_EXPORT Objid					ams_atm_obtain_node_objid (int atm_addr);
ATMC_EXPORT void					ams_atm_route_information_print (List*, char*, double, int, AtmT_Conn_Type, char*, 
																		char*, AtmT_Call_Desc*, int, int);
ATMC_EXPORT void					ams_atm_route_display_record (List*, char*, double, int, char*);
ATMC_EXPORT void					ams_atm_routed_conn_info_print (AtmT_Connection_Handle conn_handle);
ATMC_EXPORT void					ams_atm_unrouted_conn_info_print (AtmT_Connection_Handle conn_handle);
ATMC_EXPORT void					ams_atm_trunk_report_print (void * atm_state, int link_objid);
ATMC_EXPORT void					ams_atm_trunk_report_sorted_print (void * atm_state, int link_objid);
ATMC_EXPORT void					ams_atm_trunk_report_list_add (AtmT_Trunk_Report_Info * trunk_info);
ATMC_EXPORT void					ams_atm_link_fail_report_print (void* atm_state, int link_objid);
ATMC_EXPORT AtmT_Failure_Info*	    ams_atm_call_failure_info_create (void);
ATMC_EXPORT void					ams_atm_call_failure_info_add (AtmT_Failure_Info * failure_info);
ATMC_EXPORT	Boolean					ams_atm_call_failure_call_present (int call_ref);
ATMC_EXPORT void					ams_atm_call_failure_info_update (int, List*, char*, char*, int, int);
ATMC_EXPORT void					ams_atm_call_failure_release_cause_update (int call_ref, int cause);
ATMC_EXPORT	Objid					ams_atm_obtain_module_objid (int atm_addr);
ATMC_EXPORT Objid					ams_atm_obtain_node_objid_from_node_name (const char* node_name);
ATMC_EXPORT int						ams_atm_obtain_int_port_from_ext_port (AtmT_ATM_State* atm_state_ptr, int ext_port);
ATMC_EXPORT int 					ams_atm_obtain_int_port_from_port_name (AtmT_ATM_State*, char*);
ATMC_EXPORT char* 					ams_atm_obtain_port_name_from_int_port (AtmT_ATM_State*, int);
ATMC_EXPORT char*					ams_atm_link_name_get (AtmT_ATM_State*, int);
ATMC_EXPORT void                    ams_atm_conn_type_to_string_convert (AtmT_Conn_Type, char*);
ATMC_EXPORT void					ams_atm_bw_reservation_stat_handles_reg (Objid, AtmT_Port_Desc*);
ATMC_EXPORT void					ams_atm_link_utilized (AtmT_ATM_State* atm_state_ptr, int port_value,
											double new_alloc_bw);
ATMC_EXPORT void					ams_atm_link_utilized_per_qos_class_level (AtmT_ATM_State* atm_state_ptr, int port_value,
											double new_alloc_bw, int qos_class_type);
ATMC_EXPORT void					ams_atm_vc_load_stat_write (AtmT_ATM_State*, Objid, Boolean, AtmT_Call_Desc*, 
											Packet*, AtmT_Connection_Handle, int);
ATMC_EXPORT void					ams_atm_vc_throughput_util_stats_write (int, Objid, AtmT_ATM_State*, Boolean,
											AtmT_Call_Desc*, Packet*, AtmT_Connection_Handle);
ATMC_EXPORT void					ams_atm_vc_pk_stats_update_endsim (AtmT_ATM_State*);
ATMC_EXPORT void					ams_atm_vc_pk_stats_conn_update (AtmT_ATM_State*, AtmT_Connection_Handle);
ATMC_EXPORT void					ams_atm_failure_signal_to_sigmod (Objid, int, Objid);
ATMC_EXPORT AmsT_Traf_Characteristic_Desc*	ams_atm_default_ip_characteristics_set (void);

/** This function is used as a callback from oms_bgutil_segmentation_info_update().**/
/** It performs atm specific bgutil traffic segmentation and adds atm overhead.    **/ 
/** Arguments must match those of the OmsT_Bgutil_Segmentation_Func type.          **/
ATMC_EXPORT void                    ams_atm_bgutil_tracer_segment_func (OmsT_Tracer_Segm_Info* segmentation_info_ptr, 
	double old_pps, double old_bps, double overhead, double mtu, double min_segm_size, void* info_ptr);


/*-----------------------------------------------------------------------------*/
/* Declaration of functions defined in ams_atm_notif_log_support external file */
/*-----------------------------------------------------------------------------*/
ATMC_EXPORT void		ams_atm_notification_log_init (void);
ATMC_EXPORT void		ams_atm_missing_spvx_conf_log_write (void); 
ATMC_EXPORT void		ams_atm_port_number_mismatch_log_write (void);
ATMC_EXPORT void        ams_atm_sw_cell_loss_log_write (int qos_class);
ATMC_EXPORT void		ams_atm_upc_tagging_cells_log_write (int qos_class);
ATMC_EXPORT void		ams_atm_upc_discarding_cells_log_write (int qos_class);
ATMC_EXPORT void		ams_atm_max_call_count_reached_log_write (int port_num, int max_call_count);
ATMC_EXPORT void		ams_atm_duplicate_vc_log_write (int vpi_value, int vci_value, char* port_id,
										char* connection_name, AtmT_Conn_Type conn_type, int qos_class);
ATMC_EXPORT void		ams_atm_cannot_match_qos_parms_log_write (int rev_dir_flag, 
	AmsT_QoS_Parms* req_qos_parms, AmsT_QoS_Parms* sup_qos_parms);
ATMC_EXPORT void		ams_atm_bandwidth_overbook_log_write (void);
ATMC_EXPORT void		ams_atm_cannot_match_traf_parms_log_write (int rev_dir_flag, 
	AmsT_Traf_Contract* traf_con_ptr, AmsT_Traf_Parms* traf_parms_ptr);
ATMC_EXPORT void		ams_atm_cannot_admit_call_log_write (int qos_class, 
	AmsT_Traf_Contract* traf_con_ptr, AmsT_QoS_Parms* qos_parms_ptr, int rev_dir_flag);
ATMC_EXPORT void		ams_atm_cannot_admit_category_log_write (int qos_class,  
	AmsT_Traf_Contract* traf_con_ptr, double req_bw, AtmT_QoS_Level* qos_level_ptr, int rev_dir_flag);
ATMC_EXPORT void		ams_atm_cannot_route_call_log_write (int dest_atm_addr, int qos_class, 
	Objid self_id, Objid remote_node_objid, char* connection_name);
ATMC_EXPORT void		ams_atm_discard_unmapped_pkt_log_write (char* ip_addr_str);
ATMC_EXPORT void		ams_atm_link_cell_loss_log_write (void);
ATMC_EXPORT void		ams_atm_UPC_cell_loss_log_write (int);
ATMC_EXPORT void		ams_atm_buff_overflow_cell_loss_log_write (int, int, int);
ATMC_EXPORT void		ams_atm_invalid_dest_log_write (Objid);
ATMC_EXPORT void		ams_ipif_bgutil_over_non_pvc_log_write (Packet * PRG_ARG_UNUSED(pkptr), 
							int atm_dest_addr, IpT_Qos_Matching_Info* pvx_matching_info_ptr);
ATMC_EXPORT void		ams_atm_acr_less_than_tcr_log_write (double, double);
ATMC_EXPORT void 		atm_sscop_idle_state_entered_log_write (double no_resp_timer);
ATMC_EXPORT void 		atm_basetraf_no_matching_conn_found (Objid src_node_objid, 
							Objid dest_node_objid, int qos_class, int aal_type);
ATMC_EXPORT void		ams_atm_conn_carrying_bkg_traf_log_write (char*);
ATMC_EXPORT void		ams_atm_sim_eff_enabled_log_write (void);
ATMC_EXPORT void		ams_ipif_svc_disabled_log_write (int);
ATMC_EXPORT void		ams_ipif_no_vc_in_pvp_log_write (int);
ATMC_EXPORT Boolean*	ams_atm_spvx_source_status (Objid node_id, AtmT_Source_Status status);
ATMC_EXPORT void	 	ams_atm_tracer_info_modify_log_write (Objid src_objid, Objid dest_objid,
	double old_pps, double new_pps, double bw);
ATMC_EXPORT void 		ams_atm_no_epd_ppd_support_for_bgutil_log_write (int qos_class);
ATMC_EXPORT void		ams_atm_diff_atm_domains_log_write (AtmT_Conn_Type, char*, int);
ATMC_EXPORT void		ams_atm_no_per_vc_queues_with_vsvd_mode_log_write (void);
ATMC_EXPORT void		ams_atm_per_vc_with_pq_not_allowed_log_write (void);
ATMC_EXPORT void		ams_ipif_no_layer2_map_found_log_write (Packet* pkptr, 
							InetT_Address dest_address, char* interface_name);
ATMC_EXPORT void		ams_ipif_vc_name_obsolete_log_write (Packet* pkptr, 
							InetT_Address dest_address, char* interface_name, char* vc_name);

/*-----------------------------------------------------------------------------*/
/* Declaration of functions defined in ams_tm_support external file            */
/*-----------------------------------------------------------------------------*/
ATMC_EXPORT void                    ams_tm_traffic_contract_parse (Objid obj_id,
                                            AmsT_Traf_Parms* traf_parms_ptr,
                                            AmsT_QoS_Parms* qos_parms_ptr, int* aclass);
ATMC_EXPORT void                     ams_tm_verify_traffic_parameters (char* category_str, double cdvt,
                                            double in_pcr_clp0, double in_pcr_clp01, double out_pcr_clp0, double out_pcr01,
                                            double in_mcr, double out_mcr,
                                            double in_scr_clp0, double in_scr_clp01, double out_scr_clp0, double out_scr_clp01,
                                            double in_mbs_clp0, double in_mbs_clp01, double out_mbs_clp0, double out_mbs_clp01,
                                            double in_clr, double out_clr);
ATMC_EXPORT AmsT_Traf_Contract*     ams_tm_traffic_contract_copy (AmsT_Traf_Contract* traf_cont_ptr);
ATMC_EXPORT void					ams_tm_traffic_contract_pvc_connection_set (AmsT_Traf_Contract* traf_cont_ptr,
											AmsT_Conn_PVC pvc_connection);

ATMC_EXPORT AmsT_Traf_Contract*     ams_tm_traffic_contract_create (AmsT_Traf_Parms* traf_parms_ptr);
ATMC_EXPORT void                    ams_tm_obtain_buffer_configuration (AtmT_Port_Desc*, Objid my_id);
ATMC_EXPORT void                    ams_tm_buffer_configuration_print (AtmT_Port_Desc* pdesc_ptr);
ATMC_EXPORT void                    ams_tm_print_traf_parameters (AmsT_Traf_Parms* traf_parms_ptr);
ATMC_EXPORT void                    ams_tm_print_qos_parameters (AmsT_QoS_Parms* qos_parms_ptr);

ATMC_EXPORT OmsT_Qm_Queue_Info*     ams_tm_per_vc_buffer_create (OmsT_Qm_Info*, int, int, int, int);
ATMC_EXPORT AtmT_QoS_Level*         ams_tm_find_level_match (AtmT_QoS_Level**, int, AmsT_Traf_Contract*,
                                            				AmsT_QoS_Parms*, Boolean);
ATMC_EXPORT Boolean                 ams_tm_compare_qos_levels (AtmT_QoS_Level*, int,
                                            			AmsT_QoS_Parms*, AmsT_Traf_Contract*, Boolean);
ATMC_EXPORT Boolean					ams_tm_compare_qos_parms (AmsT_QoS_Parms* qos_parms_ptr1, 
											AmsT_QoS_Parms* qos_parms_ptr2, Boolean rev_dir_flag);
ATMC_EXPORT Boolean					ams_tm_compare_traf_parms (AmsT_Traf_Contract* traf_cont_ptr, 
											AmsT_Traf_Parms* traf_parms_ptr, Boolean rev_dir_flag);
ATMC_EXPORT void                    ams_tm_print_qos_levels (AtmT_VP_Desc* vp_ptr);

ATMC_EXPORT Packet*                 ams_tm_create_rm (int, int, int, int, int, double,
                                            double, int, int, int);
ATMC_EXPORT void                    ams_tm_initialize_abr_parameters (AtmT_VC_Desc* vc_ptr);
ATMC_EXPORT void                    ams_tm_set_efci_indicator (Packet*, OmsT_Qm_Queue_Info*);
ATMC_EXPORT void                    ams_tm_abr_parms_print (AtmT_VC_Desc*);
ATMC_EXPORT AtmT_AAL_Params*        ams_aal_parms_copy (AtmT_AAL_Params* aal_parms_ptr);
ATMC_EXPORT void                    ams_aal_parms_destroy ( AtmT_AAL_Params* aal_params_ptr);

ATMC_EXPORT void                    ams_tm_buffer_configuration_print_sub_function (AtmT_Queue_Configuration *queue_config_ptr);

/*---------------------------------------------------------------------*/
/* Declaration of functions defined in ams_gw external file            */
/*---------------------------------------------------------------------*/
Objid								ams_atm_layer_find (Objid src_objid);	
Objid								ams_atm_sigmod_find (Objid src_objid);	
Objid								ams_atm_rtemod_find (Objid src_objid);	

/*--------------------------------------------------------------------------*/
/* Declaration of functions defined in ams_atm_global support external file */
/*--------------------------------------------------------------------------*/
ATMC_EXPORT void		ams_atm_vc_routes_export_set (Boolean export_flag);
ATMC_EXPORT Boolean		ams_atm_vc_routes_export_get (void);
ATMC_EXPORT void		ams_atm_spvx_routed_conn_export_set (Boolean export_flag);
ATMC_EXPORT Boolean		ams_atm_spvx_routed_conn_export_get (void);
ATMC_EXPORT void		ams_atm_spvx_unrouted_conn_export_set (Boolean export_flag);
ATMC_EXPORT Boolean 	ams_atm_spvx_unrouted_conn_export_get (void);
ATMC_EXPORT void		ams_atm_record_routes_set (Boolean export_flag);
ATMC_EXPORT Boolean		ams_atm_record_routes_get (void);
ATMC_EXPORT void		ams_atm_total_calls_attempted_increment (void);
ATMC_EXPORT int			ams_atm_total_calls_attempted_get (void);
ATMC_EXPORT void		ams_atm_total_calls_rejected_increment (void);
ATMC_EXPORT int			ams_atm_total_calls_rejected_get (void);
ATMC_EXPORT void		ams_atm_spvx_setup_mode_set (int mode);
ATMC_EXPORT int			ams_atm_spvx_setup_mode_get (void);
ATMC_EXPORT void		ams_atm_spvx_demand_seq_log_export_set (Boolean);
ATMC_EXPORT Boolean		ams_atm_spvx_demand_seq_log_export_get (void);
ATMC_EXPORT void		ams_atm_rte_sim_eff_log_set (Boolean);
ATMC_EXPORT Boolean		ams_atm_rte_sim_eff_log_get (void);
ATMC_EXPORT void		ams_atm_per_vc_with_vsvd_mode_log_set (Boolean);
ATMC_EXPORT Boolean		ams_atm_per_vc_with_vsvd_mode_log_get (void);
ATMC_EXPORT void		ams_atm_demands_parsed_flag_set (void);
ATMC_EXPORT Boolean		ams_atm_demands_parsed_flag_get (void);
ATMC_EXPORT void		ams_atm_check_missing_spvx_conf (void); 

/*-----------------------------------------------------------------------------*/
/* Declaration of functions defined in ams_qm_support external file           */
/*-----------------------------------------------------------------------------*/

ATMC_EXPORT OmsT_Qm_Info* 
ams_qm_info_assign (int interface_row_index, double speed, 
	OmsT_Qm_Info *qm_info, OmsT_Buffer_Pool_Handle buffer_pool_handle);

ATMC_EXPORT OmsT_Qm_Queue_Pool*  
ams_qm_queue_pool_create (OmsT_Qm_Info *qm_info); 

ATMC_EXPORT OmsT_Qm_Attributes *
ams_qm_attributes_create (int pool_type, int no_queues, int no_pkts, Boolean create_queue_config);

ATMC_EXPORT int*
ams_qm_prio_array_create (int num_queues, OmsT_Qm_Queue_Pool* pool_ptr);

ATMC_EXPORT int*
ams_qm_pq_priority_mapping_obtain (int* priority_label, int num_queues, Boolean llq_exists);

ATMC_EXPORT void 
ams_qm_qpool_array_create (OmsT_Qm_Info * qm_info, 
	OmsT_Qm_Queue_Pool *mother_pool_ptr, int no_subpools);

ATMC_EXPORT AtmT_Queue_Configuration**
ams_qm_queue_config_mem_alloc (int num_queues);

ATMC_EXPORT void 
ams_qm_queue_add (OmsT_Qm_Info *qm_info_ptr, OmsT_Qm_Queue_Pool *pool_ptr);

ATMC_EXPORT void 
ams_qm_determine_next_queue_to_service (OmsT_Qm_Queue_Pool *pool_ptr, 
	OmsT_Qm_Queue_Pool *mother_pool_ptr);

ATMC_EXPORT int 
ams_qm_get_cur_bufsize (OmsT_Qm_Queue_Info *qinfo_ptr);

ATMC_EXPORT void 
ams_qm_set_cell_count (int cellcount);

ATMC_EXPORT void 
ams_qm_functions_register (void);

ATMC_EXPORT void 
ams_qm_pktinfo_print (Packet* pkptr, OmsT_Qm_Pkt_Info qm_pkt_info);

ATMC_EXPORT void 
ams_qm_attr_get (OmsT_Qm_Queue_Pool *pool_ptr, int attr_type, 
	int q_index, double *return_value_dbl);

ATMC_EXPORT AtmT_VC_ID**  
ams_qm_vc_id_array_update (AtmT_VC_ID** vc_id_arr_ptr, int port, int vpi, int vci, int q_index);

ATMC_EXPORT int
ams_qm_delta_slots_get (double tx_delay, double curr_time, double prev_dep_time);

ATMC_EXPORT double    
ams_qm_dequeue_time_get (OmsT_Qm_Info* qm_info, double curr_time, double prev_dep_time);

ATMC_EXPORT double    
ams_qm_service_time_get (OmsT_Qm_Info* qm_info, Packet* pkptr);

ATMC_EXPORT double 
ams_qm_intrpt_time_get (OmsT_Qm_Info *qm_info_ptr, Packet* pkptr, double curr_time, int slot_offset);

ATMC_EXPORT int
ams_qm_get_pool_weight (OmsT_Qm_Queue_Pool* pool_ptr);

ATMC_EXPORT int
ams_qm_get_cell_count (void* element);

ATMC_EXPORT Boolean
ams_qm_micro_sim_enabler (OmsT_Qm_Queue_Info* qinfo_ptr);
	
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes.	 */
#endif 	/*_AMS_ATM_INTERFACES_V3_H_INCLUDED_		 */




