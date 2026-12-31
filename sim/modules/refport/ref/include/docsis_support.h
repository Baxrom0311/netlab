/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis_support.h (1480 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis_cmts, docsis_cmts_txctl, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* Definitions of functions for docsis model.						*/

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DOCSIS_SUPPORT_H_INCLUDED_
#define _DOCSIS_SUPPORT_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include <stdio.h>
#include <stdarg.h>
#include <docsis_qos.h>


#if defined (__cplusplus)
extern "C" {
#endif

typedef struct
	{
	Stathandle thruput_bps_stathandle;
			
	Stathandle thruput_pps_stathandle;
	} DocsisT_Bus_Channel_Stathandle;

/* Functions declaration (docsis_support.ex.c )	*/
int 							docsis_int_div_up (int numerator, int denominator);
int								docsis_compute_upstream_phy_oh (int msg_size,
	                                  int FEC_codeword, int FEC_parity,
	                                  int preamble, int guard_time,
	                                  DocsisT_Phy_Last_Cdwrd last_cdwrd_shorten);
void							docsis_phs_suppress (Packet* pk_ptr, 
										char* profile_name);

Objid					docsis_support_conn_bus_objid_get (Objid mod_objid);
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _DOCSIS_SUPPORT_H_INCLUDED_ */
