/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/fddi.h (714 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of fddi/fddi_hub_proc.pr.m (ref/src/fddi_hub_proc.pr.c).
 */

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_FDDI_H_INCLUDED_
#define _FDDI_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

void fddi_tx_accelerate_attr_read (void);
Boolean	fddi_tx_accelerate (void);

/* End if for protection against multiple includes. */
#endif /* _FDDI_H_INCLUDED_ */
