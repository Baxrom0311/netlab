/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_sup_process_support.h (1585 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of sna_host, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** gna_sup_process_support.h    **/

/**	This file contains function definitions  **/
/**	for providing GNA level process registry **/

/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef	_GNA_SUP_PROCESS_SUPPORT_H_INCLUDED_
#define _GNA_SUP_PROCESS_SUPPORT_H_INCLUDED_


/***** Include Files *****/
#include 	<opnet.h>

 
#if defined (__cplusplus)
extern "C" {
#endif


/*----- Macro Definitions  -----------------*/

/*----- Data Structure Definitions  -----------------*/

/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/
Prohandle*		gna_sup_proc_app_prohandle_access (const char* tpal_addr, int app_id);
Prohandle*		gna_sup_proc_app_prohandle_insert (Prohandle* app_prohandle_ptr, const char* tpal_addr, int app_id);
Prohandle*		gna_sup_proc_phase_mcast_cli_prohandle_access (const char* tpal_addr, int transport_port);
void			gna_sup_proc_phase_mcast_cli_prohandle_insert (Prohandle* phase_mgr_prohandle_ptr, const char* tpal_addr, int transport_port);
Prohandle*		gna_sup_proc_phase_mgr_prohandle_access (const char* tpal_addr);
void			gna_sup_proc_phase_mgr_prohandle_insert (Prohandle* phase_mgr_prohandle_ptr, const char* tpal_addr);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _GNA_SUP_PROCESS_SUPPORT_H_INCLUDED_ */

