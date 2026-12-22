/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_pipeline.h (3841 bytes, 102 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_simple_cpu.pr.c and the oms_bgutil cycle.
 */
/* oms_pipeline.h: 	*/
/* Opnet Model Support package  - pipeline stage sub-package. */

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* MODIFICATION HISTORY														*/
/* 26 Jan 05 JCS	Updated comment for usage of peak_usage_info_ptr field	*/
/*					in support of NCES application tracking.				*/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_PIPELINE_H_INCLUDED_
#define _OMS_PIPELINE_H_INCLUDED_

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#include "oms_bgutil.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* special propagatioin delay value used by links to indicate that their actual delay	*/
/* should be a function of distance. 													*/
#define OMSC_PIPELINE_PROPDEL_DISTANCE_BASED	 1E+15


/* ---- (SECTION_DT) DATA TYPES ---- */

/* Enumeration specifing the operational mode of the 	*/
/* mac or hub module connected to an ethernet 			*/
/* transmitter channel.									*/
typedef enum
	{
	EthC_From_Hub = 0,
	EthC_Not_From_Hub_Full_Duplex,
	EthC_Not_From_Hub_Half_Duplex,
	EthC_Unknown_Mode
	} EthT_Pipeline_Tx_Ch_Mode;

/* State information about background traffic information 	*/
/* This information will be associated with invidual tx		*/
/* channels using op_ima_obj_state_set (). This will allow	*/
/* us to store direction specific bgutil information.		*/
typedef struct
	{
	OmsT_Bgutil_Routed_State*		routed_bgutil_state_ptr;	/* state needed for Bkg. Utilization*/
																/* This is required to be the first */
																/* element of this struct so that	*/
																/* the oms_bgutil package can get 	*/
																/* the op_ima_obj_state_get from 	*/
																/* the txch and always have a 		*/
																/* OmsT_Bgutil_Routed_State ptr. 	*/
	OmsT_Bgutil_Static_State*		static_bgutil_state_ptr;	/* state info storing static bgutil	*/
																/* information specified on links.	*/
	double							data_rate;					/* data transmission rate in bps. 	*/
	double							propagation_delay;			/* latency of link in seconds. 		*/
	char*							node_link_name_str;			/* Node-link pairs over which the	*/
																/* packets will be sent.			*/

	/* Variables used by congestion areas analysis. */
    char*						    tx_name_str;			    /* Transmitter name.			    */
    char*						    node_name_str;	            /* Node name.			            */
    char*						    link_name_str;			    /* Link name.			            */
    Boolean                         congestion_area;            /* Flag to monitor the state for    */
	   	                                                        /* the congestion area analysis.    */
	/* Used to save flow peak usage for the current bucket,	*/
	/* the bucket to track the explicit application flows	*/
	/* and the peak traffic for the run.					*/

	OmsT_Bgutil_Link_Usage_Info*	peak_usage_info_ptr;

	/* Ethernet specific pipeline stage state */
	short							chan_mode; 
	} OmsT_Pipeline_Channel_State;


/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

OMSC_EXPORT OmsT_Pipeline_Channel_State*	oms_pipeline_channel_state_create ();
OMSC_EXPORT double							oms_pipeline_prop_delay_calc (Objid link_objid);
OMSC_EXPORT EthT_Pipeline_Tx_Ch_Mode        oms_pipeline_tx_ch_mode_determine (Objid tx_ch_objid);

void			oms_pipeline_half_duplex_tim_exists_write (void);
void			oms_pipeline_half_duplex_bgutil_link_attr_write (Objid tx_objid, Objid link_objid);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif
