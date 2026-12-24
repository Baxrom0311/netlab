/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_aal_interfaces.h (4927 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* ams_aal_interfaces.h 				*/
/* File that defines data structures and constants used	*/
/* for AAL interprocess communication conventions.	*/

/****************************************/
/*	    Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_AMS_AAL_INTERFACES_H_INCLUDED_
#define _AMS_AAL_INTERFACES_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

#define AMSC_AAL_REASS_DELAY		1e-8

/* Code to distinguish timer close confirmation expiry.	*/
#define AMSC_AAL_TIMER_CC_EXP		0

/* Close confirmation timer duration -- if a REL_CMPL	*/
/* is not received within this duration, a new close	*/
/* connection request is generated.						*/
#define AMSC_AAL_TIMER_CC_DURATION 	40.0

/* Define the data structure that is used to store the	*/
/* AAL5 module-wide information.						*/
typedef struct
	{
	Objid				atm_module_objid;
	int					to_atm_stream_index;
	int					from_atm_stream_index;
	AmsT_Neighbor_Data*	neighbor_data_ptr;
	} AalT_Module_Data;

typedef struct
	{
	int					address;
	int					called_party_sap;
	int					calling_party_address;
	int					qos_class;
	int					AAL_type;
	AmsT_QoS_Parms*		qos_parms_ptr;
} AalT_Conn_Info;

typedef struct
	{
	Objid					apl_module_id;
	AtmT_Connection_Handle	atm_conn_handle;
	Ici*					aal_handle_iciptr;

	/* Temp ICIs will be removed after all changes */
	Ici*					atm_handle_iciptr;
	Ici*					apl_handle_iciptr;

	Ici*					intf_iciptr;
	AalT_Conn_Info*			connection_info_ptr;
	AmsT_Traf_Contract*		traf_con_ptr;
	Boolean					calling_node;
	double*					atm_signal_time_ptr;
	Ici*					aal_parms_iciptr;
	double					seg_rate;
	Objid					sscop_parms_objid;
	} AalT_Ptc;


typedef struct
	{
	int					release;
	Packet*				signal_pkptr;
	} AalT_Argmem;


/* Data type to store information about the current event. 	*/
/* Used when it is required to pass on the information to 	*/
/* the child processes (aal_conn or aal_sscop).				*/
typedef struct
	{
	int 	intrpt_code;
	int 	intrpt_type;
	Objid	intrpt_src;
	Ici*	intrpt_ici;
	Packet*	intrpt_data;
	int		release;
	} AmsT_Aal_Current_Ev_Info;


/* Statistics symbolic constants for AAL5. */
/* End-to-end delay. */
#define AMSC_AAL5_ETE_GLOBAL_NAME			"Global AAL5 End to End Delay (sec)"
#define AMSC_AAL5_ETE_LOCAL_OUTSTAT			0

/* End-to-end delay variation. */
#define AMSC_AAL5_ETE_VAR_GLOBAL_NAME		"Global AAL5 End to End Delay Variation (sec)"
#define AMSC_AAL5_ETE_VAR_LOCAL_OUTSTAT		1

/* ICIs used to carry information between AAL and ATM layer	*/
#define	AMSC_AAL1_PARAM_ICI_FMT				"ams_aal1_parms"
#define	AMSC_AAL2_PARAM_ICI_FMT				"ams_aal2_parms"
#define	AMSC_AAL34_PARAM_ICI_FMT			"ams_aal34_parms"

/* Constants for the AAL-1 parameter "subtype", which		*/
/* request the particular type of traffic over the AAL-1	*/
/* connection.												*/

#define	AMSC_AAL1_TRAF_SUBTYPE_NULL			0
#define	AMSC_AAL1_TRAF_SUBTYPE_VOICE		1
#define	AMSC_AAL1_TRAF_SUBTYPE_CIRCUIT		2
#define	AMSC_AAL1_TRAF_SUBTYPE_HQAUDIO		3
#define	AMSC_AAL1_TRAF_SUBTYPE_VIDEO		4

/* Constant for the AAL-1 parameter "SDT block size" which	*/
/* indicates that the Structured Data Transfer (SDT) Mode	*/
/* should be disabled (i.e., Unstructured Data Transfer		*/
/* (UDT) Mode).												*/

#define	AMSC_AAL1_SDT_DISABLED				0

/* Constant for the AAL-1 parameter "PFC payload size"		*/
/* which indicates that the cell's payload should be full.	*/

#define	AMSC_AAL1_PFC_PS_FULL				47

/* Constant for the AAL-1 parameter Constant Bit Rate		*/
#define AMSC_AAL1_CBR_ZERO					0.0

/* Constant for the AAL-1 parameter FEC enable				*/
#define AMSC_AAL1_FEC_DISABLED				0
#define AMSC_AAL1_FEC_ENABLED				1

/****** AAL1 constants	*******/

/* Constants for specifying the delay intervals associated	*/
/* with certain prcessing steps.							*/
#define	AMSC_AAL1_CIRCUIT_SETUP_DELAY	0.001
#define	AMSC_AAL1_FEC_ROW_COMPUTE_DELAY	0.0005

/* Constants for the number of bytes in the Forward Error	*/
/* Correction (FEC) buffer rows and columns.				*/
#define	AMSC_AAL1_FEC_BUFFER_COLUMNS		124
#define	AMSC_AAL1_FEC_BUFFER_ROWS			47

/* Constants for the number of bytes in the SAR_SDU, for	*/
/* both Unstructured (UDT) and Structured (SDT) Data		*/
/* Transfer modes.											*/
#define	AMSC_AAL1_SAR_SDU_SIZE_UDT			47
#define	AMSC_AAL1_SAR_SDU_SIZE_SDT_EVEN		46
#define	AMSC_AAL1_SAR_SDU_SIZE_SDT_ODD		47

/* Constant for the AAL-2 parameter Peak Cell Rate			*/
#define AMSC_AAL2_PCR_ZERO					0.0


/* Constant for AAL-34 parameter MID range					*/
#define	AMSC_AAL34_MID_RANGE_ZERO			0

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _AMS_AAL_INTERFACES_H_INCLUDED_ */


