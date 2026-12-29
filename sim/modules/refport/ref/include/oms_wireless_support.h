/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_wireless_support.h (885 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of umts_layer1_mgr, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** access_Service_net.h: Header file 		**/
/** for the Access Service Network model.	**/

/****************************************/
/*      Copyright (c) 1986-2008     	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_WIRELESS_SUPPORT_H_INCL_
#define _OMS_WIRELESS_SUPPORT_H_INCL_

#include <opnet.h>
#include <math.h>

EXTERN_C_BEGIN

Boolean	oms_wrls_support_lookup_phi_theta_get (double tx_x, double tx_y, double tx_z, double rx_x, double rx_y, double rx_z, double point_theta, double point_phi,
										   double bore_theta, double bore_phi, double* lookup_theta, double* lookup_phi);

EXTERN_C_END
	
#endif /* #ifndef _OMS_WIRELESS_SUPPORT_H_INCL_	*/
