/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mframe_supp.h (3384 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/*======================================================================================================*/
/* mframe_supp.h																						*/
/* File that declares functions defined in mframe_supp.ex.c	and defines data structures used by it		*/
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
#ifndef	_MFRAME_SUPP_H_INCLUDED_
#define _MFRAME_SUPP_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/*======================================================================================================*/
/* Included Header Files																				*/
/*======================================================================================================*/
#include <mframe.h>

/*======================================================================================================*/
/* Data Structures																						*/
/*======================================================================================================*/

/*======================================================================================================*/
/* Function Definitions																					*/
/*======================================================================================================*/
Objid					mframe_supp_get_child_row_objid (Objid parent_objid, int row_index);
int						mframe_supp_get_child_row_count (Objid parent_objid);
Objid					mframe_supp_get_table_objid (Objid parent_objid, char* attr_name);

Boolean					mframe_supp_check_all_threads_complete (MframeT_Trans* trans_ptr);
	
void					mframe_supp_copy_string (char* source_str, char* dest_str);

void                    mframe_supp_print_mframe_info (MframeT_Mframe* mframe_ptr);
void                    mframe_supp_print_svc_class_info (MframeT_Svc_Class* svc_class_ptr);
void                    mframe_supp_print_wkld_info (MframeT_Wkld* wkld_ptr);
void                    mframe_supp_print_report_class_info (MframeT_Report_Class* rpt_class_ptr);
void                    mframe_supp_print_cluster_info (MframeT_Cluster* cluster_info_ptr);
void					mframe_supp_print_lpar_info (MframeT_LPAR* lpar_ptr);
void					mframe_supp_print_wkld_grp_info (MframeT_Wkld_Grp* wkld_grp_ptr);
void					mframe_supp_print_scp_info (MframeT_Svc_Class_Period* scp_ptr);
void					mframe_supp_print_wkld_instance_info (MframeT_Wkld_Instance* wins_ptr);
void					mframe_supp_print_event (MframeT_Event* ev_ptr);
void					mframe_supp_write_to_table (MframeT_Cluster* cluster_info_ptr, MframeT_Wkld_Instance* wins_ptr, char* node_name, int table_write_code);
int						mframe_supp_str_comp (const void *a, const void * b);
Boolean					mframe_supp_is_duplicate_name (List* name_lptr, char* name);
void					mframe_supp_write_log (char* log_msg);
void					mframe_supp_error (char* msg1, char* msg2);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _MFRAME_SUPP_H_INCLUDED_ */
