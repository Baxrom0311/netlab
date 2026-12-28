/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mframe_api.h (3632 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/*======================================================================================================*/
/* mframe_api.h																							*/
/* File that defines the data structures, constants and function definitions used by models	to start 	*/
/* mainframe workload instances																			*/
/*======================================================================================================*/

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 																	*/
#ifndef	_MFRAME_API_H_INCLUDED_
#define _MFRAME_API_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/*======================================================================================================*/
/* Included Header Files																				*/
/*======================================================================================================*/
#include <mframe.h>
#include <mframe_supp.h>

/*======================================================================================================*/
/* Constants																							*/
/*======================================================================================================*/

/*======================================================================================================*/
/* Enumerated Type																						*/
/*======================================================================================================*/

/*======================================================================================================*/
/* Data Structures																						*/
/*======================================================================================================*/

/* This is the workload table.																			*/
typedef struct
	{
	List*					wins_ptr_lptr;		/* This is a list of the workload instances	that are	*/
												/* supported on this mainframe node						*/
	} MframeT_Wkld_Table;

typedef 	MframeT_Trans*			MframeT_Trans_Handle;
typedef		MframeT_Wkld_Table*		MframeT_Wkld_Table_Handle;

/*======================================================================================================*/
/* External Functions																					*/
/*======================================================================================================*/
MframeT_Wkld_Table*			Mframe_Get_Wkld_Table 				(Objid node_id);
MframeT_Trans*				Mframe_Create_Wkld_Trans_From_Name 	(MframeT_Wkld_Table* table_ptr, const char* wkld_name);
MframeT_Trans*				Mframe_Create_Wkld_Trans_From_Index (MframeT_Wkld_Table* table_ptr, int	index);
Boolean						Mframe_Trans_Valid					(MframeT_Trans* trans_ptr);
void						Mframe_Process_Wkld_Trans			(MframeT_Trans* trans_ptr, Prohandle calling_proc, void* trans_data);
void						Mframe_Process_Partial_Wkld_Trans 	(MframeT_Trans* trans_ptr, Prohandle calling_proc, void* trans_data, 
																		double excution_units, double total_execution_units);
void						Mframe_Close_Wkld_Trans				(MframeT_Trans* trans_ptr);
void						Mframe_Abort_Wkld_Trans				(MframeT_Trans* trans_ptr);

MframeT_Trans*				Mframe_Create_Trans 				(MframeT_Wkld_Instance* wins_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {'																				*/
#endif

/* End if for protection against multiple includes. 													*/
#endif /* _MFRAME_API_H_INCLUDED_ */
