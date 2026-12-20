/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_ot_support.h (1989 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** oms_ot_support.h				   **/
/** OMS OT support package			   **/
/** for simulation reports generation  **/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _OMS_OT_SUPPORT_H_INCL_
#define	_OMS_OT_SUPPORT_H_INCL_

#include <oma_ot.h>

#if defined (__cplusplus)
extern "C" {
#endif
typedef void   (* OmsT_Table_Export_Proc) (void*, int);

#define 		OMSC_OT_FILE_CLOSE		-111
//#define 		Oms_Ot_Template_Create(_name_array, _array_size) Oms_Ot_Template_Create_Core(_name_array, _name_array, _array_size)

void				Oms_Ot_File_Init ();
OmaT_Ot_Writer* 	Oms_Ot_File_Get ();
OmaT_Ot_Writer* 	Oms_Ot_File_Open ();
List*				Oms_Ot_Table_Export_Time_Get (Objid node_id, const char* table_name);
void				Oms_Ot_Table_Export_Time_Eos_Add (List* export_time_lptr);
void				Oms_Ot_Export_Intrpt_Schedule (List* export_time_lptr, OmsT_Table_Export_Proc table_export_proc);
void				Oms_Ot_File_Close ();
void				Oms_Ot_File_Close_Eos (void* PRG_ARG_UNUSED(data_ptr), int PRG_ARG_UNUSED(code));
void				Oms_Ot_File_Open_Count_Increment ();
Boolean				Oms_Ot_File_Open_Count_Decrement ();
void				Oms_Ot_EndSim_Close ();
OmaT_Ot_Template*	Oms_Ot_Template_Create_Options (const char* columns_name_array [], int array_size, int options);
OmaT_Ot_Template*	Oms_Ot_Template_Create_Core (const char* columns_tag_array [], const char* columns_title_array [], int array_size);


/* Backward compatibility */
#define Oms_Ot_Template_Create(columns_name_array,array_size)            \
        Oms_Ot_Template_Create_Options(columns_name_array,array_size,    \
        OMAC_OT_TABLE_TEMPLATE_OPT_MULTIPLE_VALUES_PER_CELL)
		

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _OMS_OT_SUPPORT_H_INCL_ */

