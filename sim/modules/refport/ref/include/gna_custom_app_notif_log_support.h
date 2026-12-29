/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_custom_app_notif_log_support.h (1907 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of sna_host, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** gna_custom_app_notif_log_support.h    **/

/**	This file contains simulation log	**/
/**	function definitions used by     	**/
/** GNA Custom Application Model.	    **/

/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef	_GNA_CUSTOM_APP_NOTIF_LOG_SUPPORT_H_INCLUDED_
#define _GNA_CUSTOM_APP_NOTIF_LOG_SUPPORT_H_INCLUDED_


/***** Include Files *****/

 
#if defined (__cplusplus)
extern "C" {
#endif


/*----- Macro Definitions  -----------------*/

/*----- Data Structure Definitions  -----------------*/


/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/
void	gna_custom_app_notification_log_init (void);
void	gna_custom_app_dupl_task_log_write (const char* task_name, const char* app_name);
void	gna_custom_app_src_to_prev_src_log_write (const char* phase_name);
void	gna_custom_app_dest_to_prev_src_log_write (const char* phase_name);
void	gna_custom_app_src_to_prev_dest_log_write (const char* phase_name);
void	gna_custom_app_dest_to_prev_dest_log_write (const char* phase_name);
void	gna_custom_app_src_to_not_applic_log_write (const char* phase_name);
void	gna_custom_app_invalid_task_log_write (const char* task_name, const char* app_name);
void	gna_custom_app_aborting_tasks_log_write (const char* app_name);
void	gna_custom_app_unused_tasks_log_write (int num_used_tasks_attr_val, int total_num_tasks, const char* app_name);
void	gna_custom_app_excess_tasks_log_write (int num_used_tasks_attr_val, int total_num_tasks, const char* app_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _GNA_CUSTOM_APP_NOTIF_LOG_SUPPORT_H_INCLUDED_ */

