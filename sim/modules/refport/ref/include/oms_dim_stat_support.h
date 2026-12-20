/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_dim_stat_support.h (2784 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_dim_stat_support.h						*/
/* OPNET Model Support package					*/
/* Dimensioned statistic support sub-package	*/

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*         7255 Woodmont Avenue         */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef _oms_dim_stat_support_h_
#define _oms_dim_stat_support_h_

/***** Includes *****/

#include "opnet.h"

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/***** Macro Definitions ****/
#define  OMSC_INVALID_DIM_STAT_HANDLE	OPC_NIL



/***** Data Structures	*****/

/* OmsT_Dim_Stat_Desc: This data structure is maintained	*/
/* in a hash table with the key string being a combination	*/
/* of the module id, group name, and the stat name.		*/
typedef struct
	{
	/* The dimension statistics works within the context	*/
	/* of defined dimensions. The following variables are	*/
	/* used to keep track of the index usage.		*/
	int			       max_dim_size;
	int			       next_dim_index;

	/* The following hash table stores stathandles based	*/
	/* on annotation strings.				*/
	PrgT_String_Hash_Table*		stathandle_table_ptr;
	} OmsT_Dim_Stat_Desc;

/* Dimensioned Statistic Handle used by calling functions	*/
/* to register and record statistic values.			*/
typedef Stathandle*			OmsT_Dim_Stat_Handle;

/***** Function Prototypes *****/

OMSC_EXPORT OmsT_Dim_Stat_Handle	Oms_Dim_Stat_Reg (Objid module_id, 
    const char* group_name, 
    const char* stat_name, 
    const char* stat_annotation_str,
    int stat_type);

OMSC_EXPORT OmsT_Dim_Stat_Handle        Oms_Dim_Stat_Handle_Get (Objid module_id, 
    const char* group_name, 
    const char* stat_name, 
    const char* stat_annotation_str, 
    int stat_type);

OMSC_EXPORT void		        
Oms_Dim_Stat_Write (OmsT_Dim_Stat_Handle dim_stathandle, double stat_value);
    
OMSC_EXPORT void		        
Oms_Dim_Stat_Write_T (OmsT_Dim_Stat_Handle dim_stathandle, double stat_value, double time);

OMSC_EXPORT void                
Oms_Dim_Stat_Rename (OmsT_Dim_Stat_Handle dim_stathandle, const char* stat_rename_str);

OMSC_EXPORT void
Oms_Dim_Stat_Annotate (OmsT_Dim_Stat_Handle dim_stathandle, const char* stat_annotation_str);

OMSC_EXPORT Boolean
Oms_Dim_Stat_Handle_Is_Valid (OmsT_Dim_Stat_Handle dim_stathandle);

OMSC_EXPORT Stathandle
Oms_Dim_Stat_Core_Stathandle_Get (OmsT_Dim_Stat_Handle dim_stathandle);

OMSC_EXPORT Stathandle *
Oms_Dim_Stat_Core_Stathandle_Pointer_Get (OmsT_Dim_Stat_Handle dim_stathandle);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _oms_dim_stat_support_h_ */

