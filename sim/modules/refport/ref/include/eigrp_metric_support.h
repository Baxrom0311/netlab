/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/eigrp_metric_support.h (3156 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_cmn_rte_table.ex.c.
 */
/** eigrp_table_support.h			  **/
/** EIGRP Model Suite support package **/
/** for eigrp tables.	              **/

/****************************************/
/*	    Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _EIGRP_METRIC_SUPPORT_H_INCL_
#define	_EIGRP_METRIC_SUPPORT_H_INCL_

#if defined (__cplusplus)
extern "C" {
#endif

#include    <eigrp.h>

/* Specifies whether the connected network can dynamically change its cost.	*/
#define	EIGRPC_CONNECTED_NETWORK_METRIC_UPDATE						OPC_FALSE

/* Constant to represent infinite metric values for		*/
/* unreachable destinations.							*/
#define EIGRPC_INFINITE_METRIC				0xFFFFFFFFU

/* EIGRP uses the exact same metric computation that	*/
/* IGRP uses. The only difference is that EIGRP			*/
/* multiplies the final value with 256 for tunning. 	*/
/* The constant	EIGRPC_METRIC_COEFFICIENT defines this	*/
/* metric computation coefficient. Please note that if	*/
/* desired, this coefficient can be set to 1 to			*/
/* increase the readability of the EIGRP tables when	*/
/* printed. This new setting will have no effect on the	*/
/* execution and performance of the eigrp model as well */
/* as any other process model. This change can be		*/
/* easily done by commenting out the first code line	*/
/* below and not commenting out the second line.		*/
#define EIGRPC_METRIC_COEFFICIENT			256

/* This constant is used to normalize the interface bandwidth.	*/
/* This value is divided by the interface bandwidth to yield 	*/
/* the normalized bandwidth, which is used in route metric		*/
/* computations. Care must be taken to convert the interface	*/
/* bandwidth into Kbps when using this factor.					*/
#define EIGRPC_BW_NORMALIZATION_FACTOR_KBPS 10000000.0

/* Delay and bandwidth for loopback interfaces.	*/
# define EIGRPC_LOOPBACK_IFACE_DELAY		500
# define EIGRPC_LOOPBACK_IFACE_BANDWIDTH	8000000

/** Function prototypes.             **/
int               eigrp_metric_component_compare_proc (const void* a_ptr, const void* b_ptr);

double            eigrp_metric_compute (double delay, double bandwidth, double reliability, double load, EigrpT_AS_Params* as_params_ptr);

void              eigrp_metric_component_table_create (void);
double            eigrp_metric_delay_bw_from_iface_speed_compute (double iface_speed);
void              eigrp_metric_connected_network_update (EigrpT_AS_Params* as_params_ptr, EigrpT_Interface_Info* received_intf_info_ptr, double metric);
double            eigrp_metric_intf_compute (IpT_Interface_Info* iface_info_ptr, EigrpT_Route* route_ptr, int intf_index, Boolean loopback_iface, 
	Eigrp_Metric_Elements* current_metric_ptr, EigrpT_AS_Params* as_params_ptr);
void            eigrp_metric_route_fields_fill (EigrpT_Route* route_ptr, EigrpT_Route_Tlv* tlv_ptr, Eigrp_Metric_Elements* metric_elements_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _EIGRP_METRIC_SUPPORT_H_INCL_ */
