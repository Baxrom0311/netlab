/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/sna_tn3270_support.h (625 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of sna_sess_cntl, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** sna_tn3270_support.h								**/
/** SNA Model suite TN3270 support package definitions.	**/
 
/****************************************/
/*  Copyright (c) 1987-2008           */
/*            by MIL 3, Inc.            */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Enumeration constant for host types.	*/
typedef enum SnaT_Host_Type
	{
	SnaC_File_Transfer_Host,
	SnaC_Terminal_Services_Host,
	SnaC_DB2_Host,
	SnaC_Print_Host
	} SnaT_Host_Type;


