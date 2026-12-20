/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_ext_file_support.h (2062 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_ext_file_support.h					*/
/* OPNET Model Support package				*/
/* External Text File support sub-package   */

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*         7255 Woodmont Avenue         */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef _oms_ext_file_support_h_
#define _oms_ext_file_support_h_

/***** Includes *****/

#include "opnet.h"

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif


/***** Constants and Typedefs *****/

#define OMSC_EXT_FILE_PROJ_SCEN_NAME	"default"
#define OMSC_EXT_FILE_GDF				"gdf"


/* OmsT_Ext_File_Desc: Data structure used to	*/
/* store information about files being opened	*/
/* for writing data from simulations.			*/
typedef struct
	{
	FILE*		file_ptr;
	char*		file_name;	/* Includes the directory name.	*/
	} OmsT_Ext_File_Desc;
typedef OmsT_Ext_File_Desc*		OmsT_Ext_File_Handle;

/***** Function Prototypes *****/

OMSC_EXPORT OmsT_Ext_File_Handle	
Oms_Ext_File_Handle_Get (
	const char*		base_name_str1,
	const char* 	base_name_str2,
	const char* 	file_extn_str);

OMSC_EXPORT void
Oms_Ext_File_Open (OmsT_Ext_File_Handle file_handle);

OMSC_EXPORT void
Oms_Ext_File_Write (
	OmsT_Ext_File_Handle	file_handle, 
	const char*				line_item_str);

OMSC_EXPORT void
Oms_Ext_File_Close (OmsT_Ext_File_Handle file_handle);
 
OMSC_EXPORT void	
Oms_Ext_File_Info_Append (
	OmsT_Ext_File_Handle	file_handle, 
	const char* 			line_item_str);

OMSC_EXPORT void	
Oms_Ext_File_Info_Prepend (
	OmsT_Ext_File_Handle	file_handle, 
	const char* 			line_item_str);

OMSC_EXPORT char*
Oms_Ext_File_Name_Get (OmsT_Ext_File_Handle file_handle);

OMSC_EXPORT void
Oms_Ext_File_Clear (const char* base_name_str1, 
	const char* base_name_str2, const char* file_extn_str);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _oms_ext_file_support_h_ */

