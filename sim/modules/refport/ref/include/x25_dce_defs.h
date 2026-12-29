/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/x25_dce_defs.h (1683 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of cloud_encap, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* x25_dce_defs.h -- Global definitions for the X.25 DCE process models */
/* The include file "x25_defs.h" must be included before this one. */

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef X25_DCE_DEF_H
#define X25_DCE_DEF_H

#if defined (__cplusplus)
extern "C" {
#endif

/* Timer indexes */

#define X25C_T10	0
#define X25C_T11	1
#define X25C_T12	2
#define X25C_T13	3

#define X25C_DCE_NUM_TIMERS		4

/* Data structure containing module-wide variables */

typedef struct
	{
	int			mv_modulus;
	int			mv_window_size;
	int			mv_max_packet_len;
	double		mv_timer_value [X25C_DCE_NUM_TIMERS];
	} X25T_DCE_Mod_Vars;

/* This structure is used to map the DTE from the DCE. */
/* These structs are elements of a list local to a DCE. */
typedef struct
        {
        X25T_Address	dte_address;
        int		data_link_index;
        int		low_two_way_channel;
        int		high_two_way_channel;
        } X25T_DCE_Addr_Info; 


/* Defines the indices for the "single" packet stream, which		*/
/* for DCEs is the high level (network) stream; all other packet	*/
/* streams come from data link (LAPB) processes.					*/

#define X25C_DCE_HL_INSTRM		0
#define X25C_DCE_HL_OUTSTRM		0

int				x25_local_list_sort (const void* ptr1, const void* ptr2);
List*			x25_dce_dte_build_table (X25T_Address address_name, Objid dce_mod_id);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* !Define X25_DCE_DEF_H */
