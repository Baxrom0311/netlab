/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_pk_support.h (3114 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/** ams_pk_support.h				**/

/****************************************/
/*	    Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_AMS_PK_SUPPORT_H_INCLUDED_
#define _AMS_PK_SUPPORT_H_INCLUDED_

/** Include directives.							**/
#include <opnet.h>

#if defined (__cplusplus)
extern "C" {
#endif

/*  Data structure for fields in the atm packet.	*/
typedef struct
    {
    int         ID;
    int         DIR;
    int         BN;
    int         CI;
    int         NI;
    int         RA;
	int			Reserved;
	double		ER;
	double		CCR;
	double		MCR;
	int			QL;
	int			SN;
	int			CRC;
    } AtmT_Frame_Fields;

/*  Data structure for fields in the ATM cell header.	*/
typedef struct
    {
	int				GFC;		/* (4 bits) Generic Flow Control information.		*/
	int				VPI;		/* (8 bits) Virtual Path Identifier.				*/
	int				VCI;		/* (16 bits) Virtual Channel Identifier.			*/
	int				PT;			/* (3 bits) Payload Type (e.g., user cell, RM cell)	*/
	int				CLP;		/* (1 bit) Cell Loss Priority.						*/

	/* The following four fields are not part of the standard ATM packet format,	*/
	/* but are defined in the OPNET model to carry useful required information.		*/
	int				port;		/* Output port at which an ATM cell uses.			*/

	int				input_VPI;	/* Input VPI at which the cell arrived.				*/
	int				input_VCI;	/* Input VCI at which the cell arrived.				*/
	int				input_Port;	/* Input port at which the cell arrived.			*/

	int				call_ref;   /* Call reference number */
    } AtmT_Cell_Header_Fields;

/* Data Structure to hold the list of nodes and list traversed	*/
typedef struct
	{
	List*		text_route_list_ptr;
	List*		record_route_list_ptr;
	} AtmT_Record_Route;

/*			Function Prototypes				*/
AtmT_Frame_Fields*			atm_pk_fdstruct_create (void);
AtmT_Frame_Fields*			atm_pk_fdstruct_copy (AtmT_Frame_Fields* pk_fd_ptr);
void						atm_pk_fdstruct_destroy (AtmT_Frame_Fields* pk_fdstruct_ptr);
void						atm_pk_fields_pkprint (void* pk_fd_ptr, Prg_List* output_list);
AtmT_Cell_Header_Fields*   	ams_atm_cell_fdstruct_create (void);
AtmT_Cell_Header_Fields*   	ams_atm_cell_fdstruct_copy (AtmT_Cell_Header_Fields* pk_fd_ptr);
void        				ams_atm_cell_fdstruct_destroy (AtmT_Cell_Header_Fields* pk_fdstruct_ptr);
void						ams_atm_cell_fdstruct_print (AtmT_Cell_Header_Fields* pk_fdstruct_ptr);
AtmT_Record_Route*			ams_atm_route_info_fdstruct_create ();
List*						ams_atm_route_info_list_copy (List* route_list_ptr);
AtmT_Record_Route*			ams_atm_route_info_fdstruct_copy (AtmT_Record_Route* record_route_ptr);
void						ams_atm_route_info_fdstruct_destroy (AtmT_Record_Route* record_route_ptr);
void						ams_atm_cell_fields_pkprint (void* pk_fdstruct_ptr, Prg_List* list);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _AMS_PK_SUPPORT_H_INCLUDED_ */
