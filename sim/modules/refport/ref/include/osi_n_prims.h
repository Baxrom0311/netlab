/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/osi_n_prims.h (1742 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of cloud_encap, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* osi_prims.h -- Definitions for the various OSI service primitives	*/
/* used for communication with the network layer in X.25 processes.		*/

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OSI_N_PRIMS_H_INCLUDED_
#define _OSI_N_PRIMS_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* The connection between these primitives and the X.25 actions			*/
/* are specified by the X.212, X.213, and X.223 Recommendations, and	*/
/* by the ISO 8878 standard.											*/

/* Network layer primitives */

#define OSIC_N_CONNECT_REQUEST				301
#define OSIC_N_CONNECT_INDICATION			302
#define OSIC_N_CONNECT_RESPONSE				303
#define OSIC_N_CONNECT_CONFIRM				304
#define OSIC_N_DISCONNECT_REQUEST			305
#define OSIC_N_DISCONNECT_INDICATION		306
#define OSIC_N_DATA_REQUEST					307
#define OSIC_N_DATA_INDICATION				308
#define OSIC_N_EXPED_DATA_REQUEST			309
#define OSIC_N_EXPED_DATA_INDICATION		310
#define OSIC_N_RESET_REQUEST				311
#define OSIC_N_RESET_INDICATION				312
#define OSIC_N_DATA_ACK_REQUEST				313
#define OSIC_N_DATA_ACK_INDICATION			314

/* These are apparently not specified by X.213 and X.223, but */
/* their functionality may be required by the X.25 process models. */

#define OSIC_N_EXPED_DATA_RESPONSE			320
#define OSIC_N_EXPED_DATA_CONFIRM			321


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OSI_N_PRIMS_H_INCLUDED_ */
