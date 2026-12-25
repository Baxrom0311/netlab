/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/igrp_ot_support.h (902 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of igrp/igrp.pr.c.
 */
/** igrp_ot_support.h				   **/
/** IGRP OT support package		   	   **/
/** for simulation reports generation  **/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IGRP_OT_SUPPORT_H_INCL_
#define	_IGRP_OT_SUPPORT_H_INCL_

#include <ip_rte_v4.h>
#include <ip_addr_v4.h>
#include <ip_cmn_rte_table.h>
#include <igrp.h>


#if defined (__cplusplus)
extern "C" {
#endif

void igrp_ot_rte_table_export (IgrpT_Rte_Table* igrp_rte_table_ptr, IpT_Rte_Module_Data* iprmd_ptr, char* node_name, int code, int as_number);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _IGRP_OT_SUPPORT_H_INCL_ */


